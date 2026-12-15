"""Read a single-track MODE1 CD or a 2048-byte DVD CHD as ISO9660."""
import collections
import ctypes as C
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'third_party/SFA3MAX_PSP_Mapping/tools'))
from inspect_iso import Iso, SECTOR


class ChdFile:
    def __init__(self, path):
        self.lib = C.CDLL(str(ROOT / 'build/tools/libalpha_chd.so'))
        self.lib.alpha_chd_open.argtypes = [C.c_char_p, C.POINTER(C.c_int)]
        self.lib.alpha_chd_open.restype = C.c_void_p
        self.lib.alpha_chd_info.argtypes = [C.c_void_p, C.POINTER(C.c_uint64),
                                           C.POINTER(C.c_uint32), C.POINTER(C.c_uint32)]
        self.lib.alpha_chd_metadata.argtypes = [C.c_void_p, C.c_uint, C.c_void_p, C.c_uint]
        self.lib.chd_read.argtypes = [C.c_void_p, C.c_uint32, C.c_void_p]
        self.lib.chd_close.argtypes = [C.c_void_p]
        self.lib.chd_error_string.argtypes = [C.c_int]
        self.lib.chd_error_string.restype = C.c_char_p
        status = C.c_int()
        self.handle = self.lib.alpha_chd_open(str(path).encode(), C.byref(status))
        if not self.handle:
            raise ValueError('CHD open: ' + self.lib.chd_error_string(status.value).decode())
        logical, hunk, unit = C.c_uint64(), C.c_uint32(), C.c_uint32()
        self.lib.alpha_chd_info(self.handle, C.byref(logical), C.byref(hunk), C.byref(unit))
        self.logical, self.hunk, self.unit = logical.value, hunk.value, unit.value
        self.cache = collections.OrderedDict()
        self.hunks_read = 0
        self.position = 0
        self.size = self.logical // self.unit * SECTOR
        self.metadata = []
        for index in range(100):
            buffer = C.create_string_buffer(512)
            if self.lib.alpha_chd_metadata(self.handle, index, buffer, len(buffer)) != 0:
                break
            self.metadata.append(buffer.value.decode())
        if self.metadata:
            valid = len(self.metadata) == 1 and 'TYPE:MODE1' in self.metadata[0]
        else:
            valid = self.unit == SECTOR
        if not valid:
            raise ValueError('Unsupported CHD track layout: ' + str(self.metadata))
        first = self.raw(0, self.unit)
        if self.unit == 2448 and first[:12] == b'\x00' + b'\xff' * 10 + b'\x00':
            self.payload_offset = 16
        elif self.unit in (2048, 2448):
            self.payload_offset = 0
        else:
            raise ValueError('Unsupported CHD unit size')

    def hunk_data(self, index):
        if index in self.cache:
            self.cache.move_to_end(index)
            return self.cache[index]
        buffer = C.create_string_buffer(self.hunk)
        status = self.lib.chd_read(self.handle, index, buffer)
        if status:
            raise ValueError('CHD hunk: ' + self.lib.chd_error_string(status).decode())
        self.hunks_read += 1
        self.cache[index] = buffer.raw
        if len(self.cache) > 64:
            self.cache.popitem(last=False)
        return self.cache[index]

    def raw(self, offset, size):
        if offset < 0 or size < 0 or size > self.logical - offset:
            raise ValueError('Read outside CHD logical span')
        result = bytearray()
        while size:
            index, local = divmod(offset, self.hunk)
            take = min(size, self.hunk - local)
            result.extend(self.hunk_data(index)[local:local + take])
            offset += take; size -= take
        return bytes(result)

    def seek(self, offset):
        if not 0 <= offset <= self.size:
            raise ValueError('Seek outside ISO view')
        self.position = offset

    def read(self, size):
        size = min(size, self.size - self.position)
        result = bytearray()
        while size:
            frame, local = divmod(self.position, SECTOR)
            take = min(size, SECTOR - local)
            result.extend(self.raw(frame * self.unit + self.payload_offset + local, take))
            self.position += take; size -= take
        return bytes(result)

    def close(self):
        if self.handle:
            self.lib.chd_close(self.handle)
            self.handle = None


class ChdIso(Iso):
    def __init__(self, path):
        self.path = Path(path)
        self.fp = ChdFile(self.path)
        self.size = self.fp.size
        self.entries, self.visited = [], set()
        pvd = self.read(16 * SECTOR, SECTOR)
        if pvd[:7] != b'\x01CD001\x01':
            raise ValueError('ISO9660 PVD not found in cooked CHD data')
        if struct.unpack_from('<H', pvd, 128)[0] != SECTOR:
            raise ValueError('Unexpected ISO sector size')
        self.volume = pvd[40:72].decode('ascii').rstrip()
        sectors = struct.unpack_from('<I', pvd, 80)[0]
        if sectors != struct.unpack_from('>I', pvd, 84)[0] or sectors * SECTOR > self.size:
            raise ValueError('Invalid ISO volume span')
        self.size = self.fp.size = sectors * SECTOR
        self.walk(struct.unpack_from('<I', pvd, 158)[0],
                  struct.unpack_from('<I', pvd, 166)[0], '')
