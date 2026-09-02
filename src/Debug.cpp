/*
 * Copyright (C) 1990-2018 Andreas Kromke, andreas.kromke@gmail.com
 *
 * This program is free software; you can redistribute it or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 3
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

/*
*
* Manages debug output
*
*/

#if !defined(NDEBUG)
// System-Header
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>       // for gettimeofday()
#include "Globals.h"
// Programm-Header
#include "Debug.h"

#define DEBUG_MILLISEC 1

// Schalter

FILE *CDebug::dbgFile = nullptr;
int CDebug::GeneralPurposeVariable = 0;


/**********************************************************************
*
* Initialises debug output
*
**********************************************************************/

void CDebug::_DebugInit(const char *debugFileName)
{
	if (debugFileName != nullptr)
	{
		dbgFile = fopen(debugFileName, "wt");
	}
    else
    {
        dbgFile = stderr;
    }
}


/**********************************************************************
*
* Helper for C code
*
**********************************************************************/

extern "C" {
const char *get_dbg_timestamp(void);
}

const char *get_dbg_timestamp(void)
{
	static char line[1024];

	time_t t = time(nullptr);
	struct tm tm;
	(void) localtime_r(&t, &tm);
    #if DEBUG_MILLISEC
    struct timeval tv;
    (void) gettimeofday(&tv, nullptr);
	sprintf(line, "(%02d:%02d:%02d.%03d)", tm.tm_hour, tm.tm_min, tm.tm_sec, (int) ((tv.tv_usec / 1000) % 1000));
    #else
	sprintf(line, "(%02d:%02d:%02d)", tm.tm_hour, tm.tm_min, tm.tm_sec);
    #endif
    return line;
}


/**********************************************************************
*
* Main debug output function
*
**********************************************************************/

void CDebug::_DebugPrint(const char *head, const char *format, va_list arglist)
{
	char line[1024];
	char *s;

	time_t t = time(nullptr);
	struct tm tm;
	(void) localtime_r(&t, &tm);
    #if DEBUG_MILLISEC
    struct timeval tv;
    (void) gettimeofday(&tv, nullptr);
	sprintf(line, "(%02d:%02d:%02d.%03d) %s", tm.tm_hour, tm.tm_min, tm.tm_sec, (int) ((tv.tv_usec / 1000) % 1000), head);
    #else
	sprintf(line, "(%02d:%02d:%02d) %s", tm.tm_hour, tm.tm_min, tm.tm_sec, head);
    #endif

	s = line + strlen(line);
	vsprintf(s, format, arglist);

	// Remove line breaks from input
	while((s = strchr(line, '\r')) != nullptr)
	{
		memmove(s, s+1, strlen(s+1) + 1);
	}
	while((s = strchr(line, '\n')) != nullptr)
	{
		memmove(s, s+1, strlen(s+1) + 1);
	}

	if (dbgFile != nullptr)
	{
		// all line break
		strcat(line, "\n");
		(void) fwrite(line, 1, strlen(line), dbgFile);
	}
	else
	{
		fprintf(stderr, "%s\n", line);
	}
}


/**********************************************************************
*
* Various debug ouput variants
*
**********************************************************************/

void CDebug::_DebugInfo(const char *format, ...)
{
	va_list arglist;
	va_start(arglist, format);

	_DebugPrint("DBG-INF ", format, arglist);
}

void CDebug::_DebugWarning(const char *format, ...)
{
	va_list arglist;
	va_start(arglist, format);

	_DebugPrint("DBG-WRN ", format, arglist);
}

void CDebug::_DebugError(const char *format, ...)
{
	va_list arglist;
	va_start(arglist, format);

	_DebugPrint("DBG-ERR ", format, arglist);
}
#endif
