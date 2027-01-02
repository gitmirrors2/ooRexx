/*----------------------------------------------------------------------------*/
/*                                                                            */
/* Copyright (c) 2027 Rexx Language Association. All rights reserved.         */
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
/*                                                                            */
/*----------------------------------------------------------------------------*/

// A library whose loader always raises an error (bug #2380). The error tells
// how many times the loader has run in this process.

#include "oorexxapi.h"

static wholenumber_t runs = 0;

static void RexxEntry loader(RexxThreadContext *context)
{
    runs++;
    context->RaiseException1(Rexx_Error_System_service_user_defined, context->WholeNumber(runs));
}

RexxRoutine0(int, OrxLoadErrorRoutine)
{
    return 1;
}

RexxMethod0(int, OrxLoadErrorMethod)
{
    return 1;
}

static RexxRoutineEntry routines[] =
{
    REXX_TYPED_ROUTINE(OrxLoadErrorRoutine, OrxLoadErrorRoutine),
    REXX_LAST_ROUTINE()
};

static RexxMethodEntry methods[] =
{
    REXX_METHOD(OrxLoadErrorMethod, OrxLoadErrorMethod),
    REXX_LAST_METHOD()
};

static RexxPackageEntry orxloaderror_package_entry =
{
    STANDARD_PACKAGE_HEADER
    REXX_INTERPRETER_4_0_0,
    "orxloaderror",
    "1.0.0",
    loader,
    NULL,
    routines,
    methods
};

OOREXX_GET_PACKAGE(orxloaderror);
