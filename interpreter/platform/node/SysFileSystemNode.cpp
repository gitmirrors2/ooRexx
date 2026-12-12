/*----------------------------------------------------------------------------*/
/*                                                                            */
/* Copyright (c) 2026 Rexx Language Association. All rights reserved.         */
/*                                                                            */
/* This program and the accompanying materials are made available under       */
/* the terms of the Common Public License v1.0 which accompanies this         */
/* distribution. A copy is also available at the following address:           */
/* https://www.oorexx.org/license.html                                        */
/*                                                                            */
/*----------------------------------------------------------------------------*/
/**
 * File names and the end of line under Node: on Windows, a Windows
 * host's.
 */

#include <emscripten.h>
#include <errno.h>
#include <fcntl.h>
#include "SysFile.hpp"
#include "SysFileSystemHosted.hpp"
#include "SysProcessNode.hpp"
#include "SysWasmHost.hpp"

// the open() flag that has Node open a file unshared (node-sharing.js, a
// --js-library of rexx_node), or 0 (other targets that link this file)
EM_JS(int, orxNodeExclusiveFlag, (), {
    return Module['orxNodeExclusive'] | 0;
});

/**
 * The host's file names (SysFileSystemHosted.hpp).
 */
HostFileNames *orxWasmFileNames()
{
    return nodeWindowsHost() ? windowsHostFileNames() : NULL;
}

/**
 * The host's end of line (SysWasmHost.hpp): a Windows host's is CR LF.
 */
extern "C" const char *orxWasmLineEnd(void)
{
    return nodeWindowsHost() ? "\r\n" : NULL;
}

/**
 * A Windows host keeps one sharing mode, RX_SH_DENYRW (an OPEN without
 * SHARED, SHAREREAD or SHAREWRITE): the file is opened unshared
 * (node-sharing.js), so that it cannot be opened again while this one is
 * open, and this open fails if it is open already.  libuv has no other
 * sharing mode: the rest, and every other host, take the C library's open(),
 * which shares.
 */
extern "C" int orxWasmOpen(const char *name, int flags, int mode, int share)
{
    int exclusive = share == RX_SH_DENYRW && nodeWindowsHost() ? orxNodeExclusiveFlag() : 0;
    if (exclusive == 0)
    {
        return -2;
    }
    int fd = open(name, flags | exclusive, mode);
    if (fd == -1 && errno == EBUSY)
    {
        errno = EACCES;         // a sharing violation, as natively
    }
    return fd;
}
