#include <Windows.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

typedef struct { int newmode; } _startupinfo;
static int g_argc = 0;
static int g_startup_calls = 0;
static int g_startup_result = 0;
static int g_startup_output_mask = 7;
static bool g_delay_startup = false;
static int g_startup_argc = 7;

#ifdef UNICODE
static wchar_t g_program[] = L"fixture.exe";
static wchar_t g_probe[] = L"/probe=value";
static wchar_t g_duplicate[] = L"--probe=second";
static wchar_t g_equals[] = L"--double=a=b";
static wchar_t g_empty[] = L"/empty=";
static wchar_t g_flag[] = L"/flag";
static wchar_t g_omega[] = L"/unicode=\x03A9";
static wchar_t *g_argv[] = { g_program, g_probe, g_equals, g_empty, g_flag, g_omega, g_duplicate, NULL };
static wchar_t *g_envp[] = { NULL };
static TCHAR **g_startup_argv = g_argv;
#else
static char g_program[] = "fixture.exe";
static char g_probe[] = "/probe=value";
static char g_duplicate[] = "--probe=second";
static char g_equals[] = "--double=a=b";
static char g_empty[] = "/empty=";
static char g_flag[] = "/flag";
static char g_omega[] = "/unicode=ok";
static char *g_argv[] = { g_program, g_probe, g_equals, g_empty, g_flag, g_omega, g_duplicate, NULL };
static char *g_envp[] = { NULL };
static TCHAR **g_startup_argv = g_argv;
#endif

static TCHAR **g_crt_argv = NULL;

#define __MSVC_FUNC_H__
#pragma warning(push)
#pragma warning(disable:4273) // Test definitions intentionally replace imported CRT accessors.
#ifdef UNICODE
extern "C" int *__cdecl __p___argc(void) { return &g_argc; }
extern "C" wchar_t ***__cdecl __p___wargv(void) { return &g_crt_argv; }
extern "C" int __cdecl __wgetmainargs(int *argc, wchar_t ***argv, wchar_t ***envp, int, _startupinfo *)
#else
extern "C" int *__cdecl __p___argc(void) { return &g_argc; }
extern "C" char ***__cdecl __p___argv(void) { return &g_crt_argv; }
extern "C" int __cdecl __getmainargs(int *argc, char ***argv, char ***envp, int, _startupinfo *)
#endif
{
	++g_startup_calls;
	if(g_delay_startup) Sleep(1);
	if(g_startup_output_mask & 1) *argc = g_startup_argc;
	if(g_startup_output_mask & 2) *argv = g_startup_argv;
	if(g_startup_output_mask & 4) *envp = g_envp;
	if((g_startup_result == 0) && ((g_startup_output_mask & 3) == 3))
	{
		g_argc = g_startup_argc;
		g_crt_argv = g_startup_argv;
	}
	return g_startup_result;
}
#pragma warning(pop)

#include "../../Contrib/StdUtils/src/ParameterParser.cpp"

RTL_CRITICAL_SECTION g_pStdUtilsMutex;

#ifdef UNICODE
bool wcs_whitespace(const wchar_t c) { return (c == L' ') || (c == L'\t'); }
const wchar_t *wcstrim_left(const wchar_t *const input)
{
	const wchar_t *result = input;
	while(wcs_whitespace(*result)) ++result;
	return result;
}
#define TEST_MAIN wmain
#define TEST_STR_CMP wcscmp
#else
bool str_whitespace(const char c) { return (c == ' ') || (c == '\t'); }
const char *strtrim_left(const char *const input)
{
	const char *result = input;
	while(str_whitespace(*result)) ++result;
	return result;
}
#define TEST_MAIN main
#define TEST_STR_CMP strcmp
#endif

static int test_existing_crt_snapshot(void)
{
	g_argc = 7;
	g_crt_argv = g_argv;
	int argc = 0;
	TCHAR **argv = NULL;
	if(!get_mainargs(&argc, &argv)) return 1;
	return ((argc == 7) && (argv == g_argv) && (g_startup_calls == 0)) ? 0 : 2;
}

static int test_successful_initialization(void)
{
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_result = 0;
	g_startup_output_mask = 7;
	int argc = -7;
	TCHAR **argv = NULL;
	if(!get_mainargs(&argc, &argv)) return 1;
	if((argc != 7) || (argv != g_argv) || (g_startup_calls != 1)) return 2;
	return 0;
}

static int test_partial_initialization_outputs(void)
{
	for(int mask = 0; mask < 8; ++mask)
	{
		g_argc = 0;
		g_crt_argv = NULL;
		g_startup_result = -1;
		g_startup_output_mask = mask;
		int argc = 73;
		TCHAR **argv = g_argv;
		const bool initialized = get_mainargs(&argc, &argv);
		const bool has_valid_argv = ((mask & 3) == 3);
		if(initialized != has_valid_argv) return 1;
		if(has_valid_argv)
		{
			// On older supported runtimes the internal CRT return value is not reliable;
			// use the returned argc/argv representation as the initialization signal.
			if((argc != 7) || (argv != g_argv)) return 2;
		}
		else if((argc != 73) || (argv != g_argv))
		{
			return 3;
		}
	}
	return 0;
}

static int test_success_after_controlled_empty_failure(void)
{
	int argc = 73;
	TCHAR **argv = g_argv;
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_result = -1;
	g_startup_output_mask = 0;
	if(get_mainargs(&argc, &argv)) return 1;
	if((argc != 73) || (argv != g_argv)) return 2;

	// Reset the fake CRT globals before the next call. This does not assert
	// that the real CRT can be retried after a partial initialization failure.
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_result = 0;
	g_startup_output_mask = 7;
	if(!get_mainargs(&argc, &argv)) return 3;
	if((argc != 7) || (argv != g_argv)) return 4;
	return 0;
}

static int test_success_status_requires_valid_shape(void)
{
	int argc = 73;
	TCHAR **argv = g_argv;
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_result = 0;
	g_startup_output_mask = 7;
	g_startup_argc = 0;
	g_startup_argv = g_argv;
	if(get_mainargs(&argc, &argv)) return 1;
	if((argc != 73) || (argv != g_argv)) return 2;

	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_argc = 7;
	g_startup_argv = NULL;
	if(get_mainargs(&argc, &argv)) return 3;
	if((argc != 73) || (argv != g_argv)) return 4;

	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_argc = -1;
	g_startup_argv = g_argv;
	if(get_mainargs(&argc, &argv)) return 5;
	if((argc != 73) || (argv != g_argv)) return 6;

	g_startup_argc = 7;
	g_startup_argv = g_argv;
	return 0;
}

static int test_negative_argc_rejected(void)
{
	int argc = 73;
	TCHAR **argv = g_argv;
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_result = 0;
	g_startup_output_mask = 7;
	g_startup_argc = -1;
	g_startup_argv = g_argv;
	if(get_mainargs(&argc, &argv)) return 1;
	if((argc != 73) || (argv != g_argv)) return 2;
	g_startup_argc = 7;
	return 0;
}

static int test_public_failure_mapping(void)
{
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_result = -1;
	g_startup_output_mask = 1;
	g_startup_argc = 7;
	g_startup_argv = g_argv;
	if(commandline_get_cnt() != -1) return 1;
	TCHAR value[32] = { 0 };
	if(commandline_get_arg(T("probe"), value, _countof(value))) return 2;
	if(commandline_get_raw(0, value, _countof(value))) return 3;
	return 0;
}

static int test_legacy_crt_result_ignored_for_valid_vector(void)
{
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_result = -1;
	g_startup_output_mask = 3;
	g_startup_argc = 7;
	g_startup_argv = g_argv;
	return (commandline_get_cnt() == 6) ? 0 : 1;
}

static int test_negative_argc_public_count(void)
{
	g_argc = -1;
	g_crt_argv = g_argv;
	g_startup_result = 0;
	g_startup_output_mask = 7;
	g_startup_argc = -1;
	g_startup_argv = g_argv;
	return (commandline_get_cnt() == -1) ? 0 : 1;
}

static int test_parser_semantics_and_bounds(void)
{
	TCHAR value[32] = { 0 };
	if(!commandline_get_arg(T("probe"), value, _countof(value)) || TEST_STR_CMP(value, T("value"))) return 1;
	if(!commandline_get_arg(T("PROBE"), value, _countof(value)) || TEST_STR_CMP(value, T("value"))) return 2;
	if(!commandline_get_arg(T("double"), value, _countof(value)) || TEST_STR_CMP(value, T("a=b"))) return 3;
	if(!commandline_get_arg(T("empty"), value, _countof(value)) || value[0] != T('\0')) return 4;
	if(!commandline_get_arg(T("flag"), value, _countof(value)) || value[0] != T('\0')) return 5;
	if(commandline_get_arg(T("missing"), value, _countof(value))) return 6;
#ifdef UNICODE
	if(!commandline_get_arg(T("unicode"), value, _countof(value)) || TEST_STR_CMP(value, T("\x03A9"))) return 7;
#else
	if(!commandline_get_arg(T("unicode"), value, _countof(value)) || TEST_STR_CMP(value, T("ok"))) return 7;
#endif
	if(commandline_get_cnt() != 6) return 8;
	if(!commandline_get_raw(0, value, _countof(value)) || TEST_STR_CMP(value, T("/probe=value"))) return 9;
	if(!commandline_get_raw(5, value, _countof(value)) || TEST_STR_CMP(value, T("--probe=second"))) return 10;
	if(commandline_get_raw(-1, value, _countof(value))) return 11;
	if(commandline_get_raw(6, value, _countof(value))) return 12;
	if(commandline_get_raw(INT_MAX, value, _countof(value))) return 13;
	if(commandline_get_raw(0, NULL, 0)) return 14;
	if(commandline_get_raw(0, NULL, _countof(value))) return 15;
	if(commandline_get_raw(0, value, 0)) return 16;

	struct guarded_buffer { TCHAR before; TCHAR value[1]; TCHAR after; } guarded;
	guarded.before = T('L'); guarded.value[0] = T('x'); guarded.after = T('R');
	if(!commandline_get_raw(0, guarded.value, _countof(guarded.value))) return 17;
	if((guarded.value[0] != T('\0')) || (guarded.before != T('L')) || (guarded.after != T('R'))) return 18;
	return 0;
}

static DWORD WINAPI concurrent_snapshot_reader(LPVOID)
{
	for(int i = 0; i < 200; ++i)
	{
		if(commandline_get_cnt() != 6) return 1;
	}
	return 0;
}

static int test_concurrent_first_snapshot(void)
{
	g_argc = 0;
	g_crt_argv = NULL;
	g_startup_calls = 0;
	g_startup_result = 0;
	g_startup_argc = 7;
	g_startup_argv = g_argv;
	g_startup_output_mask = 7;
	g_delay_startup = true;
	HANDLE threads[8] = {};
	size_t started = 0;
	for(size_t i = 0; i < _countof(threads); ++i)
	{
		threads[i] = CreateThread(NULL, 0, concurrent_snapshot_reader, NULL, 0, NULL);
		if(!threads[i]) break;
		++started;
	}
	if(started > 0) WaitForMultipleObjects(static_cast<DWORD>(started), threads, TRUE, INFINITE);
	int result = (started == _countof(threads)) ? 0 : 1;
	for(size_t i = 0; i < started; ++i)
	{
		DWORD thread_result = DWORD(-1);
		GetExitCodeThread(threads[i], &thread_result);
		CloseHandle(threads[i]);
		if(thread_result != 0) result = 2;
	}
	g_delay_startup = false;
	if(result != 0) return result;
	return (g_startup_calls == 1) ? 0 : 3;
}

static int test_raw_index_intmax(void)
{
	g_argc = 7;
	g_crt_argv = g_argv;
	TCHAR value[32] = { 0 };
	return commandline_get_raw(INT_MAX, value, _countof(value)) ? 1 : 0;
}

static int test_raw_null_destination(void)
{
	g_argc = 7;
	g_crt_argv = g_argv;
	return commandline_get_raw(0, NULL, 8) ? 1 : 0;
}

int TEST_MAIN(void)
{
	InitializeCriticalSection(&g_pStdUtilsMutex);
	TCHAR selected_test[64] = {};
	const DWORD selected_length = GetEnvironmentVariable(T("STDUTILS_TEST_CASE"), selected_test, _countof(selected_test));
	int rc = 0;
	if(selected_length > 0)
	{
		if(TEST_STR_CMP(selected_test, T("snapshot")) == 0)
		{
			rc = test_partial_initialization_outputs();
		}
		else if(TEST_STR_CMP(selected_test, T("invalid-argc")) == 0)
		{
			rc = test_negative_argc_rejected();
		}
		else if(TEST_STR_CMP(selected_test, T("public-failure")) == 0)
		{
			rc = test_public_failure_mapping();
		}
		else if(TEST_STR_CMP(selected_test, T("legacy-result")) == 0)
		{
			rc = test_legacy_crt_result_ignored_for_valid_vector();
		}
		else if(TEST_STR_CMP(selected_test, T("public-negative-argc")) == 0)
		{
			rc = test_negative_argc_public_count();
		}
		else if(TEST_STR_CMP(selected_test, T("raw-index")) == 0)
		{
			rc = test_raw_index_intmax();
		}
		else if(TEST_STR_CMP(selected_test, T("raw-buffer")) == 0)
		{
			rc = test_raw_null_destination();
		}
		else
		{
			rc = 99;
		}
	}
	else
	{
		rc = test_existing_crt_snapshot();
		if(!rc) rc = test_successful_initialization();
		if(!rc) rc = test_partial_initialization_outputs();
		if(!rc) rc = test_success_after_controlled_empty_failure();
		if(!rc) rc = test_success_status_requires_valid_shape();
		if(!rc) rc = test_public_failure_mapping();
		if(!rc) rc = test_legacy_crt_result_ignored_for_valid_vector();
		if(!rc) rc = test_negative_argc_public_count();
		g_argc = 7;
		g_crt_argv = g_argv;
		if(!rc) rc = test_parser_semantics_and_bounds();
		if(!rc) rc = test_concurrent_first_snapshot();
	}
	DeleteCriticalSection(&g_pStdUtilsMutex);
	if(rc)
	{
		fprintf(stderr, "ParameterParser ownership/bounds regression failed: %d\n", rc);
		return rc;
	}
	puts("ParameterParser current-upstream snapshot, semantics and bounds passed");
	return 0;
}
