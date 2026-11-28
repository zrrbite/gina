#pragma once

/*
 * Pre-included into termio's term.cpp on Linux (see console/CMakeLists.txt).
 *
 * glibc's <sys/ioctl.h> declares `struct termio` at global scope, and termio's
 * namespace of the same name then fails to compile ("'struct termio'
 * redeclared as different kind of entity"). termio never uses the struct, so
 * the header is included here once under another name; its include guard keeps
 * term.cpp's own #include from bringing `termio` back. bullet-ble itself is
 * untouched; renaming the namespace there is the real fix, and its owner's call.
 */

#define termio glibc_struct_termio
#include <sys/ioctl.h>
#include <termios.h>
#undef termio
