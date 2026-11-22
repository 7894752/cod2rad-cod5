/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include "q_shared.h"
#include "universal/assertive.h"
#include <stdarg.h>
#include <stdio.h>
#include "cmdlib.h"

static const char *punctuation[] = {"+=", "-=", "*=", "/=", "&=", "|=", "++", "--", "&&", "||", "<=", ">=", "==", "!=", 0};

extern "C"
{
	ParseThreadInfo g_parse = {
	    {{"", 1, false, true, false, false, true, "", "", 1, 0, ""}},
	    0,
	    0,
	    0,
	    {0}};
}

ParseThreadInfo *Com_GetParseThreadInfo();

/*
=============
Com_GetCurrentParseInfo
=============
*/
inline parseInfo_t *Com_GetCurrentParseInfo()
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	return &parse->parseInfo[parse->parseInfoNum];
}

/*
=============
SkipWhitespace
=============
*/
static const char *SkipWhitespace(const char *data, int *hasNewLines)
{
	int c;
	parseInfo_t *pi = Com_GetCurrentParseInfo();

	while ((c = *data) <= ' ')
	{
		if (!c)
			return 0;
		if (c == '\n')
		{
			++pi->lines;
			*hasNewLines = 1;
		}
		++data;
	}
	return data;
}

/*
=============
Com_ParseCSV
=============
*/
static char *Com_ParseCSV(const char **data_p, int allowLineBreaks)
{
	const char *nextData;
	const char *data;
	unsigned int len;
	parseInfo_t *pi;
	ParseThreadInfo *parse;

	data = *data_p;
	parse = Com_GetParseThreadInfo();
	pi = &parse->parseInfo[parse->parseInfoNum];
	len = 0;
	pi->token[0] = 0;

	if (!allowLineBreaks)
	{
		if (*data == '\r' || *data == '\n')
			return pi->token;
	}
	else
	{
		while (*data == '\r' || *data == '\n')
			++data;
	}

	parse->prevTokenPos = parse->tokenPos;
	parse->tokenPos = data;

	for (; *data && *data != ',' && *data != '\n'; ++data)
	{
		if (*data == '\r')
		{
			continue;
		}
		else if (*data != '"')
		{
			if (len < MAX_TOKEN_CHARS - 1)
				pi->token[len++] = *data;
		}
		else
		{
			++data;
			while (1)
			{
				const char current = *data;
				if (current == '"')
				{
					if (data[1] != '"')
						break;
					if (len < MAX_TOKEN_CHARS - 1)
						pi->token[len++] = '"';
					data += 2;
				}
				else
				{
					if (len < MAX_TOKEN_CHARS - 1)
						pi->token[len++] = current;
					++data;
				}
			}
		}
	}

	if (*data && *data != '\n')
		++data;
	if (*data || len)
		nextData = data;
	else
		nextData = 0;

	*data_p = nextData;
	pi->token[len] = 0;
	return pi->token;
}

/*
=============
Com_GetParseThreadInfo
=============
*/
ParseThreadInfo *Com_GetParseThreadInfo()
{
	return &g_parse;
}

/*
=============
Com_InitParseInfo
=============
*/
static void Com_InitParseInfo(parseInfo_t *pi)
{
	pi->lines = 1;
	pi->ungetToken = false;
	pi->spaceDelimited = true;
	pi->keepStringQuotes = false;
	pi->csv = false;
	pi->negativeNumbers = false;
	pi->errorPrefix = "";
	pi->warningPrefix = "";
	pi->backup_lines = 0;
	pi->backup_text = 0;
}

/*
=============
Com_BeginParseSession
=============
*/
void Com_BeginParseSession(const char *filename)
{
	int n = g_parse.parseInfoNum;
	if (n == MAX_PARSE_INFO - 1)
	{
		Com_Printf(CON_CHANNEL_PARSERSCRIPT, "Already parsing:\n");
		for (int i = 0; i < g_parse.parseInfoNum; ++i)
			Com_Printf(CON_CHANNEL_PARSERSCRIPT, "%i. %s\n", i, g_parse.parseInfo[i].parseFile);
		Com_Error(ERR_FATAL, "Com_BeginParseSession: session overflow trying to parse %s\n", filename);
	}
	parseInfo_t *pi = &g_parse.parseInfo[++g_parse.parseInfoNum];
	Com_InitParseInfo(pi);
	pi->parseFile = filename;
}

/*
=============
Com_EndParseSession
=============
*/
void Com_EndParseSession()
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	if (!parse->parseInfoNum)
		Com_Error(ERR_FATAL, "Com_EndParseSession: session underflow");
	--parse->parseInfoNum;
}

/*
=============
Com_ParseExt
=============
*/
static char *Com_ParseExt(const char **data_p, int allowLineBreaks)
{
	int j;
	int l;
	char c;
	char ca;
	char cb;
	int hasNewLines;
	const char *data;
	const char **punc;
	int len;
	parseInfo_t *pi;
	ParseThreadInfo *parse;

	hasNewLines = 0;
	parse = Com_GetParseThreadInfo();
	pi = &parse->parseInfo[parse->parseInfoNum];

	iassert(data_p);
	data = *data_p;
	len = 0;
	pi->token[0] = 0;

	if (!data)
	{
		*data_p = 0;
		return pi->token;
	}

	pi->backup_lines = pi->lines;
	pi->backup_text = *data_p;

	if (pi->csv)
		return Com_ParseCSV(data_p, allowLineBreaks);

	while (1)
	{
		data = SkipWhitespace(data, &hasNewLines);
		if (!data)
		{
			*data_p = 0;
			return pi->token;
		}
		if (hasNewLines && !allowLineBreaks)
			return pi->token;

		c = *data;

		if (c == '/' && data[1] == '/')
		{
			while (*data && *data != '\n')
				++data;
			continue;
		}

		if (c == '/' && data[1] == '*')
		{
			while (*data && (*data != '*' || data[1] != '/'))
			{
				if (*data == '\n')
					++pi->lines;
				++data;
			}
			if (*data)
				data += 2;
			continue;
		}

		break;
	}

	parse->prevTokenPos = parse->tokenPos;
	parse->tokenPos = data;

	if (c == '"')
	{
		if (pi->keepStringQuotes)
			pi->token[len++] = '"';
		++data;
		while (1)
		{
			ca = *data++;
			if (ca == '\\' && (*data == '"' || *data == '\\'))
			{
				ca = *data++;
			}
			else if (ca == '"' || !ca)
			{
				if (pi->keepStringQuotes)
					pi->token[len++] = '"';
				pi->token[len] = 0;
				*data_p = data;
				return pi->token;
			}
			else if (*data == '\n')
			{
				++pi->lines;
			}
			if (len < MAX_TOKEN_CHARS - 1)
				pi->token[len++] = ca;
		}
	}

	if (pi->spaceDelimited)
	{
		do
		{
			if (len < MAX_TOKEN_CHARS - 1)
				pi->token[len++] = c;
			c = *++data;
		} while (c > ' ');
	}
	else if ((c >= '0' && c <= '9') || (pi->negativeNumbers && c == '-' && data[1] >= '0' && data[1] <= '9') || (c == '.' && data[1] >= '0' && data[1] <= '9'))
	{
		do
		{
			if (len < MAX_TOKEN_CHARS - 1)
				pi->token[len++] = c;
			c = *++data;
		} while ((c >= '0' && c <= '9') || c == '.');

		if (c == 'e' || c == 'E')
		{
			if (len < MAX_TOKEN_CHARS - 1)
				pi->token[len++] = c;
			cb = *++data;
			if (cb == '-' || cb == '+')
			{
				if (len < MAX_TOKEN_CHARS - 1)
					pi->token[len++] = cb;
				cb = *++data;
			}
			do
			{
				if (len < MAX_TOKEN_CHARS - 1)
					pi->token[len++] = cb;
				cb = *++data;
			} while (cb >= '0' && cb <= '9');
		}

		if (len == MAX_TOKEN_CHARS)
			len = 0;
		pi->token[len] = 0;
		*data_p = data;
		return pi->token;
	}
	else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '/' || c == '\\')
	{
		do
		{
			if (len < MAX_TOKEN_CHARS - 1)
				pi->token[len++] = c;
			c = *++data;
		} while ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9'));

		if (len == MAX_TOKEN_CHARS)
			len = 0;
		pi->token[len] = 0;
		*data_p = data;
		return pi->token;
	}
	else
	{
		for (punc = punctuation; *punc; ++punc)
		{
			l = strlen(*punc);

			for (j = 0; j < l; ++j)
			{
				if (data[j] != (*punc)[j])
					break;
			}
			if (j == l)
			{
				memcpy(pi->token, *punc, l);
				pi->token[l] = 0;
				data += l;
				*data_p = data;
				return pi->token;
			}
		}

		pi->token[0] = *data;
		pi->token[1] = 0;
		*data_p = data + 1;
		return pi->token;
	}

	if (len == MAX_TOKEN_CHARS)
		len = 0;
	pi->token[len] = 0;
	*data_p = data;
	return pi->token;
}

/*
=============
Com_GetCurrentParseLine
=============
*/
int Com_GetCurrentParseLine()
{
	ParseThreadInfo *parse = &g_parse;
	return parse->parseInfo[parse->parseInfoNum].lines;
}

/*
=============
Com_ScriptErrorDrop
=============
*/
void Com_ScriptErrorDrop(const char *msg, ...)
{
	char string[4096];
	va_list argptr;
	va_start(argptr, msg);
	_vsnprintf(string, sizeof(string), msg, argptr);
	va_end(argptr);
	parseInfo_t *pi = Com_GetCurrentParseInfo();
	if (g_parse.parseInfoNum)
		Com_Error(ERR_DROP, "%sFile %s, line %i: %s", pi->errorPrefix, pi->parseFile, pi->lines, string);
	Com_Error(ERR_DROP, "%s", string);
}

/*
=============
Com_ScriptError
=============
*/
void Com_ScriptError(const char *msg, ...)
{
	char string[4096];
	va_list argptr;
	va_start(argptr, msg);
	_vsnprintf(string, sizeof(string), msg, argptr);
	va_end(argptr);
	parseInfo_t *pi = Com_GetCurrentParseInfo();
	if (g_parse.parseInfoNum)
		Com_PrintWarning(CON_CHANNEL_PARSERSCRIPT, "%sFile %s, line %i: %s", pi->warningPrefix, pi->parseFile, pi->lines, string);
	else
		Com_PrintWarning(CON_CHANNEL_PARSERSCRIPT, "%s", string);
}

/*
=============
Com_ScriptWarning
=============
*/
void Com_ScriptWarning(const char *msg, ...)
{
	char string[4096];
	va_list args;
	va_start(args, msg);
	_vsnprintf(string, sizeof(string), msg, args);
	va_end(args);
	parseInfo_t *pi = Com_GetCurrentParseInfo();
	if (g_parse.parseInfoNum)
		Com_PrintError(CON_CHANNEL_PARSERSCRIPT, "%sFile %s, line %i: %s", pi->warningPrefix, pi->parseFile, pi->lines, string);
	else
		Com_PrintError(CON_CHANNEL_PARSERSCRIPT, "%s", string);
}

/*
==============
Com_Parse

Parse a token out of a string
Will never return NULL, just empty strings

If "allowLineBreaks" is qtrue then an empty
string will be returned if the next token is
a newline.
==============
*/
const char *Com_Parse(const char **data_p)
{
	parseInfo_t *pi = Com_GetCurrentParseInfo();
	if (pi->ungetToken)
	{
		pi->ungetToken = false;
		*data_p = pi->backup_text;
		pi->lines = pi->backup_lines;
	}
	return Com_ParseExt(data_p, 1);
}

/*
=============
Com_ParseOnLine
=============
*/
const char *Com_ParseOnLine(
	const char **data_p)
{
	parseInfo_t *pi = Com_GetCurrentParseInfo();

	if (pi->ungetToken)
	{
		pi->ungetToken = false;
		if (!pi->spaceDelimited)
			return pi->token;
		*data_p = pi->backup_text;
		pi->lines = pi->backup_lines;
	}
	return Com_ParseExt(data_p, false);
}

/*
=============
Com_UngetToken
=============
*/
void Com_UngetToken()
{
	ParseThreadInfo *parse = &g_parse;
	parseInfo_t *pi = &parse->parseInfo[parse->parseInfoNum];

	if (pi->ungetToken)
		Com_ScriptErrorDrop("UngetToken called twice");
	pi->ungetToken = true;
	parse->tokenPos = parse->prevTokenPos;
}

/*
=============
Com_MatchToken
=============
*/
int Com_MatchToken(const char **buf_p, const char *match, int warning)
{
	const char *token = Com_Parse(buf_p);

	if (!strcmp(token, match))
		return 1;
	if (warning)
		Com_ScriptWarning(
		    "MatchToken: got '%s', expected '%s'\n",
		    token,
		    match);
	else
		Com_ScriptErrorDrop(
		    "MatchToken: got '%s', expected '%s'\n",
		    token,
		    match);
	return 0;
}

/*
=============
Com_SkipBracedSection
=============
*/
int Com_SkipBracedSection(
	const char **program,
	unsigned int startDepth,
	int iMaxNesting)
{
	int nestingExceeded = 0;
	int depth = startDepth;
	const char *token;
	do
	{
		token = Com_Parse(program);
		if (!token[1])
		{
			if (token[0] == '{')
			{
				if (depth == iMaxNesting)
					nestingExceeded = 1;
				else
					++depth;
			}
			else if (token[0] == '}')
			{
				--depth;
			}
		}
	} while (depth && *program);

	return nestingExceeded;
}

/*
=============
Com_SkipRestOfLine
=============
*/
void Com_SkipRestOfLine(const char **data)
{
	int c;
	ParseThreadInfo *parse;
	parseInfo_t *pi;
	const char *p;

	parse = Com_GetParseThreadInfo();
	pi = &parse->parseInfo[parse->parseInfoNum];
	p = *data;
	if (*data)
	{
		while (true)
		{
			c = *p;
			if (!c)
				break;
			++p;
			if (c == '\n')
			{
				++pi->lines;
				break;
			}
		}
		*data = p;
	}
}

/*
=============
Com_ParseRestOfLine
=============
*/
const char *Com_ParseRestOfLine(const char **data_p)
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	const char *token;

	parse->line[0] = 0;
	for (;;)
	{
		token = Com_ParseOnLine(data_p);
		if (!token[0])
			break;
		if (parse->line[0])
			strcat(parse->line, " ");
		strcat(parse->line, token);
	}
	return parse->line;
}

/*
=============
Com_ParseFloat
=============
*/
float Com_ParseFloat(const char **buf_p)
{
	const char *token;

	token = Com_Parse(buf_p);
	return (float)atof(token);
}

/*
=============
Com_ParseFloatOnLine
=============
*/
float Com_ParseFloatOnLine(const char **buf_p)
{
	const char *token;

	token = Com_ParseOnLine(buf_p);
	return (float)atof(token);
}

/*
=============
Com_Parse1DMatrix
=============
*/
void Com_Parse1DMatrix(const char **buf_p, int x, float *m)
{
	int i;

	Com_MatchToken(buf_p, "(", 0);
	for (i = 0; i < x; i++)
		m[i] = (float)atof(Com_Parse(buf_p));
	Com_MatchToken(buf_p, ")", 0);
}

/*
=============
Com_Parse2DMatrix
=============
*/
void Com_Parse2DMatrix(const char **buf_p, int y, int x, float *m)
{
	int i;

	Com_MatchToken(buf_p, "(", 0);
	for (i = 0; i < y; i++)
		Com_Parse1DMatrix(buf_p, x, m + i * x);
	Com_MatchToken(buf_p, ")", 0);
}

/*
=============
Com_Parse3DMatrix
=============
*/
void Com_Parse3DMatrix(const char **buf_p, int z, int y, int x, float *m)
{
	int i;

	Com_MatchToken(buf_p, "(", 0);
	for (i = 0; i < z; i++)
		Com_Parse2DMatrix(buf_p, y, x, m + i * x * y);
	Com_MatchToken(buf_p, ")", 0);
}
