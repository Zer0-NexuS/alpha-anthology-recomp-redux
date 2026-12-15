"""Bounded libarchive readers, including an ISO streamed out of a split RAR."""
import ctypes as C
import ctypes.util
from pathlib import Path

LIB = C.CDLL(ctypes.util.find_library('archive') or 'libarchive.so.13')


def declare(name, result, *args):
    function = getattr(LIB, name)
    function.restype, function.argtypes = result, args
    return function


new = declare('archive_read_new', C.c_void_p)
all_formats = declare('archive_read_support_format_all', C.c_int, C.c_void_p)
all_filters = declare('archive_read_support_filter_all', C.c_int, C.c_void_p)
open_files = declare('archive_read_open_filenames', C.c_int, C.c_void_p,
                     C.POINTER(C.c_char_p), C.c_size_t)
next_header = declare('archive_read_next_header', C.c_int, C.c_void_p, C.POINTER(C.c_void_p))
entry_name = declare('archive_entry_pathname_utf8', C.c_char_p, C.c_void_p)
entry_size = declare('archive_entry_size', C.c_int64, C.c_void_p)
entry_type = declare('archive_entry_filetype', C.c_uint, C.c_void_p)
read_data = declare('archive_read_data', C.c_ssize_t, C.c_void_p, C.c_void_p, C.c_size_t)
free = declare('archive_read_free', C.c_int, C.c_void_p)
error = declare('archive_error_string', C.c_char_p, C.c_void_p)
READ = C.CFUNCTYPE(C.c_ssize_t, C.c_void_p, C.c_void_p, C.POINTER(C.c_void_p))
open_stream = declare('archive_read_open', C.c_int, C.c_void_p, C.c_void_p,
                      C.c_void_p, READ, C.c_void_p)


class Archive:
    def __init__(self, paths=None, parent=None):
        self.handle = new()
        if not self.handle:
            raise MemoryError('Cannot create archive reader')
        self.callback_error = None
        self._check(all_formats(self.handle))
        self._check(all_filters(self.handle))
        if paths is not None:
            self.names = (C.c_char_p * (len(paths) + 1))(
                *[str(Path(x).resolve()).encode() for x in paths], None)
            self._check(open_files(self.handle, self.names, 1024 * 1024))
        elif parent is not None:
            self.parent = parent
            self.buffer = C.create_string_buffer(1024 * 1024)

            @READ
            def read_callback(archive, client, output):
                try:
                    count = parent.read_into(self.buffer, len(self.buffer))
                    output[0] = C.cast(self.buffer, C.c_void_p)
                    return count
                except BaseException as exc:
                    self.callback_error = exc
                    return -1

            self.callback = read_callback
            self._check(open_stream(self.handle, None, None, self.callback, None))
        else:
            raise ValueError('Supply paths or a parent entry stream')

    def _check(self, status):
        if status < 0:
            text = error(self.handle)
            raise ValueError(text.decode(errors='replace') if text else f'Archive error {status}')

    def next(self):
        entry = C.c_void_p()
        status = next_header(self.handle, C.byref(entry))
        if self.callback_error:
            raise self.callback_error
        if status == 1:
            return None
        self._check(status)
        raw_name = entry_name(entry)
        if raw_name is None:
            raise ValueError('Archive entry has no UTF-8 name')
        return dict(path=raw_name.decode(), size=entry_size(entry), type=entry_type(entry))

    def read_into(self, buffer, size):
        n = read_data(self.handle, buffer, size)
        self._check(n)
        return n

    def read(self, size):
        buffer = C.create_string_buffer(size)
        n = self.read_into(buffer, size)
        return buffer.raw[:n]

    def close(self):
        if self.handle:
            free(self.handle)
            self.handle = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
