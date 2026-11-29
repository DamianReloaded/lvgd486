/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#include "logging.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void logMessage(const char* level, const char* fmt, va_list args)
{
    time_t now = time(NULL);
    struct tm* localTime = localtime(&now);

    if (localTime != NULL)
    {
        fprintf(stderr, "[%02d:%02d:%02d] ",
            localTime->tm_hour,
            localTime->tm_min,
            localTime->tm_sec);
    }

    fprintf(stderr, "[%s] ", level);
    vfprintf(stderr, fmt, args);
    fputc('\n', stderr);
    fflush(stderr);
}

void logDebug(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    logMessage("DEBUG", fmt, args);
    va_end(args);
}

void logInfo(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    logMessage("INFO", fmt, args);
    va_end(args);
}

void logWarn(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    logMessage("WARN", fmt, args);
    va_end(args);
}

void logError(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    logMessage("ERROR", fmt, args);
    va_end(args);
}

void logFatal(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    logMessage("FATAL", fmt, args);
    va_end(args);

    abort();
}