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
/*                                                                            */
/*----------------------------------------------------------------------------*/
/*****************************************************************************/
/*                                                                           */
/* The loader and the unloader of a library (bug #2303).                     */
/*                                                                           */
/* They are native code and run without the kernel lock, so other threads    */
/* and other instances can run meanwhile. They must not use the library      */
/* until the loader has ended, and no instance can be created until the      */
/* unloaders have ended. The cases:                                          */
/*                                                                           */
/*  0  a second instance requires the library while its loader runs          */
/*  1  a second instance calls a routine of the library, without requiring   */
/*     it, while its loader runs                                             */
/*  2  the loader itself uses the library: it must not wait for itself       */
/*  3  the loaders of two libraries, on two threads, require each other's    */
/*     library: they must not wait for each other for ever                   */
/*  4  as 3, but each loader does it from another instance that it creates   */
/*  5  a second instance requires the library while its loader runs, and the */
/*     loader fails: the second instance must not wait for ever, and must    */
/*     not be told that the library is loaded (bug #2380)                    */
/*  6  a second instance is created while the unloader runs, and the         */
/*     unloader creates an instance itself, which must not wait              */
/*  7  the loader fails only the first time: the library can be registered   */
/*     again, and then it works (bug #2380)                                  */
/*  8  the loader fails, and another library has a routine of the same name: */
/*     that one can still be called (bug #2380)                              */
/*                                                                           */
/* The unloader of a library whose loader has failed does not run.           */
/*                                                                           */
/* The libraries are registered with RegisterLibrary(), so that there is no  */
/* library file to find. A watchdog gives up after a fixed wall time and     */
/* reports a hang.                                                           */
/*                                                                           */
/* Usage: library_loading <case> [cycles] [watchdog-seconds]                 */
/*                                                                           */
/* Prints "case <n> ok" and exits with 0 when every cycle worked. Exit       */
/* codes: 1 something failed, 2 bad usage, 99 the watchdog fired, which      */
/* means a hang.                                                             */
/*                                                                           */
/*****************************************************************************/

#include "oorexxapi.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

static std::atomic<bool> finished(false);

static int testCase = 0;

// what the loaders and the unloader do, reset for every cycle
static std::atomic<int>  loadersStarted(0);
static std::atomic<bool> ready(false);           // the loader of LLONE has ended
static std::atomic<bool> unloaderStarted(false);
static std::atomic<bool> unloaderEnded(false);
static std::atomic<bool> failed(false);


static void pause(int milliseconds)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}


/**
 * Report a failure.
 */
static void fail(const char *message)
{
    fprintf(stderr, "%s\n", message);
    failed = true;
}


/**
 * Run some Rexx code that returns a whole number.
 *
 * @return The number, or -1 if there was an error.
 */
static int run(RexxThreadContext *context, const char *code)
{
    int value = -1;
    RexxRoutineObject routine = context->NewRoutine("library_loading", code, strlen(code));
    if (routine != NULLOBJECT)
    {
        RexxObjectPtr result = context->CallRoutine(routine, NULLOBJECT);
        if (!context->CheckCondition() && result != NULLOBJECT)
        {
            context->Int32(result, &value);
        }
    }
    if (context->CheckCondition())
    {
        context->DisplayCondition();
        context->ClearCondition();
        return -1;
    }
    return value;
}


/**
 * Run some Rexx code in an instance of its own.
 *
 * @return The number it returns, or -1 if there was an error.
 */
static int runInInstance(const char *code)
{
    RexxInstance *instance = NULL;
    RexxThreadContext *context = NULL;
    // NOTE: RexxCreateInterpreter returns 1 for success and 0 for failure
    if (RexxCreateInterpreter(&instance, &context, NULL) != 1)
    {
        fail("could not create an interpreter instance");
        return -1;
    }
    int value = run(context, code);
    instance->Terminate();
    return value;
}


/**
 * Cases 3 and 4: require the library that the other thread is loading.
 */
static void requireOther(RexxThreadContext *context, const char *code)
{
    loadersStarted++;
    while (loadersStarted < 2)
    {
        pause(1);
    }
    if ((testCase == 3 ? run(context, code) : runInInstance(code)) != 1)
    {
        fail("a loader could not require the other library");
    }
}


static void RexxEntry loaderOne(RexxThreadContext *context)
{
    switch (testCase)
    {
        case 0:
        case 1:
            loadersStarted++;
            pause(300);
            break;

        case 2:
            // not ready yet, but it can be used
            if (run(context, "return LLOneReady()\n::requires 'LLONE' LIBRARY\n") != 0)
            {
                fail("the loader could not use its own library");
            }
            break;

        case 3:
        case 4:
            requireOther(context, "return 1\n::requires 'LLTWO' LIBRARY\n");
            break;

        case 5:
            loadersStarted++;
            pause(300);
            context->RaiseException1(Rexx_Error_System_service_user_defined, context->String("loader failed"));
            return;

        case 7:
        case 8:
            if (++loadersStarted == 1)
            {
                context->RaiseException1(Rexx_Error_System_service_user_defined, context->String("loader failed"));
                return;
            }
            break;
    }
    ready = true;
}


static void RexxEntry loaderTwo(RexxThreadContext *context)
{
    requireOther(context, "return 1\n::requires 'LLONE' LIBRARY\n");
}


static void RexxEntry unloaderOne(RexxThreadContext *context)
{
    ready = false;
    if (testCase == 6)
    {
        unloaderStarted = true;
        pause(300);
        if (runInInstance("return 1") != 1)
        {
            fail("the unloader could not use an instance");
        }
    }
    unloaderEnded = true;
}


RexxRoutine0(int, LLOneReady)
{
    return ready ? 1 : 0;
}

static RexxRoutineEntry routinesOne[] =
{
    REXX_TYPED_ROUTINE(LLOneReady, LLOneReady),
    REXX_LAST_ROUTINE()
};

static RexxPackageEntry packageOne =
{
    STANDARD_PACKAGE_HEADER
    REXX_INTERPRETER_4_0_0,
    "LLONE",
    "1.0.0",
    loaderOne,
    unloaderOne,
    routinesOne,
    NULL
};

// case 8: another library with a routine of the same name
RexxRoutine0(int, LLThreeReady)
{
    return 3;
}

static RexxRoutineEntry routinesThree[] =
{
    REXX_TYPED_ROUTINE(LLOneReady, LLThreeReady),
    REXX_LAST_ROUTINE()
};

static RexxPackageEntry packageThree =
{
    STANDARD_PACKAGE_HEADER
    REXX_INTERPRETER_4_0_0,
    "LLTHREE",
    "1.0.0",
    NULL,
    NULL,
    routinesThree,
    NULL
};

static RexxPackageEntry packageTwo =
{
    STANDARD_PACKAGE_HEADER
    REXX_INTERPRETER_4_0_0,
    "LLTWO",
    "1.0.0",
    loaderTwo,
    NULL,
    NULL,
    NULL
};


/**
 * Create an instance, load a library in it, and terminate it.
 *
 * @param name     The name of the library.
 * @param package  The library.
 * @param other    A thread that must end before the instance is terminated.
 */
static void load(const char *name, RexxPackageEntry *package, std::thread *other)
{
    RexxInstance *instance = NULL;
    RexxThreadContext *context = NULL;
    if (RexxCreateInterpreter(&instance, &context, NULL) != 1)
    {
        fail("could not create an interpreter instance");
        return;
    }
    context->RegisterLibrary(name, package);
    // only the loader of case 5 raises an error
    if ((context->CheckCondition() != 0) != (testCase == 5))
    {
        fail(testCase == 5 ? "no error from the loader" : "error from the loader");
    }
    context->ClearCondition();
    if (other != NULL)
    {
        other->join();
    }
    instance->Terminate();
}


/**
 * Cases 7 and 8: a loader that fails the first time.
 */
static void loadAgain()
{
    RexxInstance *instance = NULL;
    RexxThreadContext *context = NULL;
    if (RexxCreateInterpreter(&instance, &context, NULL) != 1)
    {
        fail("could not create an interpreter instance");
        return;
    }
    if (testCase == 8 && !context->RegisterLibrary("LLTHREE", &packageThree))
    {
        fail("could not register the other library");
    }

    context->RegisterLibrary("LLONE", &packageOne);
    if (!context->CheckCondition())
    {
        fail("no error from the loader");
    }
    context->ClearCondition();

    if (testCase == 8)
    {
        if (run(context, "return LLOneReady()") != 3)
        {
            fail("the routine of the other library is lost");
        }
    }
    else
    {
        if (run(context, "signal on syntax; return LLOneReady(); syntax: return condition('o')~code * 1000") != 43100)
        {
            fail("a routine of a library that is not loaded was found");
        }
        if (!context->RegisterLibrary("LLONE", &packageOne) || context->CheckCondition())
        {
            fail("the library could not be registered again");
        }
        if (run(context, "return LLOneReady()\n::requires 'LLONE' LIBRARY\n") != 1)
        {
            fail("the library does not work after the second attempt");
        }
    }
    instance->Terminate();
}


/**
 * One cycle of the given case.
 *
 * @return true if everything worked.
 */
static bool cycle()
{
    loadersStarted = 0;
    ready = false;
    unloaderStarted = false;
    unloaderEnded = false;

    if (testCase >= 7)
    {
        loadAgain();
        if (unloaderEnded != (testCase == 7))
        {
            fail(testCase == 7 ? "the unloader has not run" : "the unloader of a library that is not loaded has run");
        }
        return !failed;
    }

    // An instance that is there all the time would keep the libraries loaded,
    // so every thread has its own.
    std::thread other([]
    {
        switch (testCase)
        {
            case 0:
            case 1:
            case 5:
                while (loadersStarted == 0)
                {
                    pause(1);
                }
                if (testCase == 5)
                {
                    // there is no library file, so it cannot be loaded from here
                    if (runInInstance("return .context~package~loadLibrary('LLONE')") != 0)
                    {
                        fail("a library whose loader failed counts as loaded");
                    }
                }
                else if (runInInstance(testCase == 0 ? "return LLOneReady()\n::requires 'LLONE' LIBRARY\n" : "return LLOneReady()") != 1)
                {
                    fail("the library was used before its loader had ended");
                }
                break;

            case 3:
            case 4:
                load("LLTWO", &packageTwo, NULL);
                break;

            case 6:
            {
                while (!unloaderStarted)
                {
                    pause(1);
                }
                RexxInstance *instance = NULL;
                RexxThreadContext *context = NULL;
                if (RexxCreateInterpreter(&instance, &context, NULL) != 1)
                {
                    fail("could not create an interpreter instance");
                    break;
                }
                if (!unloaderEnded)
                {
                    fail("an instance was created before the unloader had ended");
                }
                instance->Terminate();
                break;
            }
        }
    });

    // in case 6 the other thread waits for our Terminate()
    load("LLONE", &packageOne, testCase == 6 ? NULL : &other);
    if (testCase == 6)
    {
        other.join();
    }
    if (unloaderEnded == (testCase == 5))
    {
        fail(testCase == 5 ? "the unloader of a library that is not loaded has run" : "the unloader has not run");
    }
    return !failed;
}


/**
 * Give up after a fixed wall time and report a hang.
 */
static void watchdog(int seconds)
{
    for (int tenths = 0; tenths < seconds * 10; tenths++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (finished)
        {
            return;
        }
    }
    fprintf(stderr, "WATCHDOG: no progress after %d seconds, treating this as a hang\n", seconds);
    fflush(stderr);
    std::_Exit(99);
}


int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s <case 0-8> [cycles] [watchdog-seconds]\n", argv[0]);
        return 2;
    }

    testCase = atoi(argv[1]);
    int cycles = argc > 2 ? atoi(argv[2]) : 3;
    int watchdogSeconds = argc > 3 ? atoi(argv[3]) : 30;

    if (testCase < 0 || testCase > 8 || cycles < 1 || watchdogSeconds < 1)
    {
        fprintf(stderr, "case must be 0 to 8; cycles and watchdog-seconds must be positive\n");
        return 2;
    }

    std::thread(watchdog, watchdogSeconds).detach();

    for (int i = 0; i < cycles; i++)
    {
        if (!cycle())
        {
            finished = true;
            return 1;
        }
    }

    finished = true;
    printf("case %d ok\n", testCase);
    return 0;
}
