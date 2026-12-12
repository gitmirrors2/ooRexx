/*----------------------------------------------------------------------------*/
/*                                                                            */
/* Copyright (c) 2026 Rexx Language Association. All rights reserved.         */
/*                                                                            */
/* This program and the accompanying materials are made available under       */
/* the terms of the Common Public License v1.0 which accompanies this         */
/* distribution. A copy is also available at the following address:           */
/* https://www.oorexx.org/license.html                                        */
/*                                                                            */
/* Redistribution and use in source and binary forms, with or                 */
/* without modification, are permitted provided that the following            */
/* conditions are met:                                                        */
/*                                                                            */
/* Redistributions of source code must retain the above copyright             */
/* notice, this list of conditions and the following disclaimer.              */
/* Redistributions in binary form must reproduce the above copyright          */
/* notice, this list of conditions and the following disclaimer in            */
/* the documentation and/or other materials provided with the distribution.   */
/*                                                                            */
/* Neither the name of Rexx Language Association nor the names                */
/* of its contributors may be used to endorse or promote products             */
/* derived from this software without specific prior written permission.      */
/*                                                                            */
/* THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS        */
/* "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT          */
/* LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS          */
/* FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT   */
/* OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,      */
/* SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED   */
/* TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA,        */
/* OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY     */
/* OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING    */
/* NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS         */
/* SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.               */
// Sharing modes for the Node command line (the target rexx_node, which
// reaches the host's files with NODERAWFS): a --js-library, included by
// -sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE.
//
// On a Windows host, orxWasmOpen() (interpreter/platform/node/
// SysFileSystemNode.cpp) asks for a file that nobody else may open while it
// is open, and that cannot be opened while it is open elsewhere (Windows'
// _SH_DENYRW), by adding Module.orxNodeExclusive to the flags of an
// ordinary open().  Emscripten passes those flags to Node through
// NODEFS.flagsForNode(), which refuses a flag it does not know; here that
// one becomes libuv's UV_FS_O_EXLOCK (uv/win.h, 0x10000000: no sharing),
// which Node does not list in fs.constants but passes on in a number.  It
// is a bit that no flag of Emscripten's C library uses.  Without this
// library (another target), Module.orxNodeExclusive is not there and the
// flag is never asked for.
addToLibrary({
  $orxNodeSharing__deps: ['$NODEFS'],
  $orxNodeSharing__postset: 'orxNodeSharing();',
  $orxNodeSharing: () => {
    var flagsForNode = NODEFS.flagsForNode;
    NODEFS.flagsForNode = (flags) => {
      if (flags & 0x10000000) return flagsForNode(flags & ~0x10000000) | 0x10000000;
      return flagsForNode(flags);
    };
    Module['orxNodeExclusive'] = 0x10000000;
  },
});
