// Copyright (C) 2026 Lubos Dolezel
//
// The "C.UTF-8" locale: the UTF-8 character type with the collation, messages, money, number and time conventions of the "C"
// locale. The expected values are what the same calls give on macOS 26.7.3 (black-box run of this program).
// Build: clang locale-c-utf8.c
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>
#include <xlocale.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	const char* r = setlocale(LC_ALL, "C.UTF-8");
	CHECK(r != NULL && strcmp(r, "C.UTF-8") == 0);
	if (r == NULL)
		return 1;

	const int categories[] = { LC_COLLATE, LC_CTYPE, LC_MESSAGES, LC_MONETARY, LC_NUMERIC, LC_TIME };
	for (int i = 0; i < 6; i++)
		CHECK(strcmp(setlocale(categories[i], NULL), "C.UTF-8") == 0);

	// The character type is UTF-8
	CHECK(strcmp(nl_langinfo(CODESET), "UTF-8") == 0);
	CHECK(MB_CUR_MAX == 4);
	wchar_t wc = 0;
	mbstate_t state;
	memset(&state, 0, sizeof(state));
	CHECK(mbrtowc(&wc, "\xc3\x89", 2, &state) == 2 && wc == 0xc9);
	CHECK(iswupper(0xc9) && towlower(0xc9) == 0xe9);
	CHECK(wcwidth(0x4e2d) == 2);

	// The rest is as in the "C" locale: collation by code point, no grouping or currency, English dates
	CHECK(strcoll("a", "B") > 0);
	CHECK(strcoll("z", "\xc3\xa9") < 0);
	CHECK(wcscoll(L"a", L"B") > 0);
	CHECK(strcmp(localeconv()->decimal_point, ".") == 0);
	CHECK(localeconv()->thousands_sep[0] == '\0');
	CHECK(localeconv()->currency_symbol[0] == '\0');
	time_t epoch = 0;
	struct tm tm;
	gmtime_r(&epoch, &tm);
	char text[128];
	strftime(text, sizeof(text), "%A %B %x %X %p", &tm);
	CHECK(strcmp(text, "Thursday January 01/01/70 00:00:00 AM") == 0);
	CHECK(strcmp(nl_langinfo(YESEXPR), "^[yY]") == 0);

	locale_t loc = newlocale(LC_ALL_MASK, "C.UTF-8", NULL);
	CHECK(loc != NULL);
	if (loc != NULL)
	{
		setlocale(LC_ALL, "C");
		uselocale(loc);
		CHECK(strcmp(nl_langinfo(CODESET), "UTF-8") == 0 && MB_CUR_MAX == 4);
		uselocale(LC_GLOBAL_LOCALE);
		freelocale(loc);
	}

	// From the environment
	setlocale(LC_ALL, "C");
	setenv("LANG", "C.UTF-8", 1);
	unsetenv("LC_ALL");
	unsetenv("LC_CTYPE");
	unsetenv("LC_COLLATE");
	unsetenv("LC_MESSAGES");
	unsetenv("LC_MONETARY");
	unsetenv("LC_NUMERIC");
	unsetenv("LC_TIME");
	r = setlocale(LC_ALL, "");
	CHECK(r != NULL && strcmp(r, "C.UTF-8") == 0);
	CHECK(strcmp(nl_langinfo(CODESET), "UTF-8") == 0);

	// The name is matched as written
	CHECK(setlocale(LC_ALL, "C.utf8") == NULL);
	CHECK(setlocale(LC_ALL, "POSIX.UTF-8") == NULL);

	printf(g_failures ? "FAILED %d checks\n" : "PASS locale-c-utf8\n", g_failures);
	return g_failures != 0;
}
