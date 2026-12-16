#!/usr/bin/env python3
"""Compile the CP Changer fragment program with the installed shaderc library."""

import ctypes
from pathlib import Path
import sys


def compile_fragment(source, output, include):
    library = ctypes.CDLL('libshaderc.so.1')
    pointer = ctypes.c_void_p

    def function(name, result, arguments):
        action = getattr(library, 'shaderc_' + name)
        action.restype = result
        action.argtypes = arguments
        return action

    common = (include/'common.glsl').read_text()
    text = source.read_text().replace('#include "common.glsl"', common).encode()
    compiler = function('compiler_initialize', pointer, [])()
    options = function('compile_options_initialize', pointer, [])()
    if not compiler or not options:
        raise RuntimeError('Could not initialize shaderc')
    function('compile_options_set_optimization_level', None, [pointer, ctypes.c_int])(options, 2)
    result = function('compile_into_spv', pointer,
                      [pointer, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int,
                       ctypes.c_char_p, ctypes.c_char_p, pointer])(
                          compiler, text, len(text), 1, source.name.encode(), b'main', options)
    try:
        status = function('result_get_compilation_status', ctypes.c_int, [pointer])(result)
        if status:
            error = function('result_get_error_message', ctypes.c_char_p, [pointer])(result)
            raise RuntimeError(error.decode())
        length = function('result_get_length', ctypes.c_size_t, [pointer])(result)
        data = function('result_get_bytes', pointer, [pointer])(result)
        output.write_bytes(ctypes.string_at(data, length))
    finally:
        function('result_release', None, [pointer])(result)
        function('compile_options_release', None, [pointer])(options)
        function('compiler_release', None, [pointer])(compiler)


if __name__ == '__main__':
    arguments = sys.argv[1:]
    include = Path(next(value[2:] for value in arguments if value.startswith('-I')))
    compile_fragment(Path(arguments[-3]), Path(arguments[-1]), include)
