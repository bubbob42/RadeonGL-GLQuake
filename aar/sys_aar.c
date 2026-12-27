/*
 * Quake system layer on AAR, adapted from the ZZ9000 GLQuake port.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "quakedef.h"
#include <aar/app.h>
#include <aar/note.h>
#include <limits.h>
#include <malloc.h>

#if AAR_API_MINOR < 6
#error "GLQuake needs AAR SDK 0.6 or later"
#endif

AAR_NOTE(0, 0, AAR_GROUP_DISPLAY | AAR_GROUP_GL, AAR_GROUP_INPUT | AAR_GROUP_AUDIO)

qboolean isDedicated;

void Sys_mkdir(char *path)
{
	int rc = aar_dir_create(path);
	if (rc != AAR_OK && rc != AAR_E_EXIST)
		Sys_Printf("mkdir %s failed (%d)\n", path, rc);
}

int Sys_FileOpenRead(char *path, int *handle)
{
	aar_stat st;
	int fd;

	*handle = -1;
	if (aar_file_stat(path, &st) != AAR_OK || st.mode != AAR_MODE_FILE || st.size > INT_MAX)
		return -1;
	fd = aar_file_open(path, AAR_FILE_READ);
	if (fd < 0)
		return -1;
	*handle = fd;
	return (int)st.size;
}

int Sys_FileOpenWrite(char *path)
{
	int fd = aar_file_open(path, AAR_FILE_WRITE | AAR_FILE_CREATE | AAR_FILE_TRUNCATE);
	if (fd < 0)
		Sys_Printf("open %s for write failed (%d)\n", path, fd);
	return fd < 0 ? -1 : fd;
}

void Sys_FileClose(int handle)
{
	if (handle >= 0)
		aar_file_close(handle);
}

void Sys_FileSeek(int handle, int position)
{
	int64_t pos;
	if (aar_file_seek(handle, position, AAR_SEEK_SET, &pos) != AAR_OK)
		Sys_Error("Sys_FileSeek failed");
}

int Sys_FileRead(int handle, void *dest, int count)
{
	uint32_t n;
	if (count < 0 || aar_file_read(handle, dest, count, &n) != AAR_OK)
		return -1;
	return (int)n;
}

int Sys_FileWrite(int handle, void *data, int count)
{
	uint32_t n;
	if (count < 0 || aar_file_write(handle, data, count, &n) != AAR_OK) {
		Sys_Printf("Sys_FileWrite failed (%d bytes)\n", count);
		return -1;
	}
	return (int)n;
}

int Sys_FileTime(char *path)
{
	aar_stat st;
	return aar_file_stat(path, &st) == AAR_OK ? (int)st.mtime : -1;
}

static qboolean quitting;

static void sys_log(qboolean fatal, char *fmt, va_list ap)
{
	char text[4096];
	const char *prefix = "Error: ";
	size_t len = fatal ? strlen(prefix) : 0;
	int n;

	if (fatal)
		memcpy(text, prefix, len);
	n = vsnprintf(text + len, sizeof text - len, fmt, ap);
	if (n < 0 && !fatal)
		return;
	if (n >= 0)
		len += (size_t)n;
	if (len >= sizeof text)
		len = sizeof text - 1;
	if (fatal) {
		uint32_t written;
		text[len++] = '\n';
		if (aar_console_write(text, len, &written) == AAR_OK)
			return;
	}
	aar_log(text, len);
}

void Sys_Error(char *error, ...)
{
	va_list ap;

	va_start(ap, error);
	sys_log(true, error, ap);
	va_end(ap);
	if (!quitting) {
		quitting = true;
		Host_Shutdown();
	}
	exit(1);
}

void Sys_Printf(char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	sys_log(false, fmt, ap);
	va_end(ap);
}

void Sys_Quit(void)
{
	quitting = true;
	Host_Shutdown();
	exit(0);
}

/* No host-side dedicated console or writable code on AAR. */
char *Sys_ConsoleInput(void) { return NULL; }
void Sys_Sleep(void) { aar_sleep_us(1000); }
void Sys_HighFPPrecision(void) {}
void Sys_LowFPPrecision(void) {}
void Sys_SetFPCW(void) {}

static uint64_t time_base;

double Sys_FloatTime(void)
{
	return (double)(aar_time_us() - time_base) * 0.000001;
}

/*
 * Hunk_HighAllocName hands out blocks downwards from membase + memsize,
 * rounding only the block sizes to 16. An odd hunk end therefore misaligns
 * every high allocation, including the temp buffer models are loaded into,
 * and the VFP loads of model floats (vldr) take an alignment fault on ARM.
 * Keep the base and the size 16-byte aligned.
 */
#define HUNK_ALIGN 16u

/* The old runtime handed Quake a fixed 96 MiB region and the hunk took all
 * of it but 4 MiB.  The AAR heap is dynamic, so the default is the same 92
 * MiB, limited to what the pool can still give (less a reserve for stdio
 * buffers and newlib) and never below 16 MiB. */
#define HUNK_DEFAULT_BYTES (92u * 1024u * 1024u)
#define HUNK_RESERVE_BYTES (8u * 1024u * 1024u)
#define HUNK_MIN_BYTES (16u * 1024u * 1024u)

static int hunk_bytes(void)
{
	aar_heap_info heap;
	uint64_t room;
	int mem = 0;
	int j;

	j = COM_CheckParm("-heapsize");
	if (j && j < com_argc - 1)
		mem = Q_atoi(com_argv[j + 1]) * 1024;
	j = COM_CheckParm("-mem");
	if (j && j < com_argc - 1)
		mem = (int)(Q_atof(com_argv[j + 1]) * 1024.0 * 1024.0);
	if (mem > 0)
		return mem & ~(int)(HUNK_ALIGN - 1u);

	memset(&heap, 0, sizeof heap);
	if (aar_get_heap_info(&heap) != AAR_OK || heap.pool_free <= HUNK_RESERVE_BYTES)
		return (int)HUNK_MIN_BYTES;
	room = heap.pool_free - HUNK_RESERVE_BYTES;
	if (room > HUNK_DEFAULT_BYTES)
		room = HUNK_DEFAULT_BYTES;
	if (room < HUNK_MIN_BYTES)
		room = HUNK_MIN_BYTES;
	return (int)(room & ~(uint64_t)(HUNK_ALIGN - 1u));
}

int aar_main(int argc, char **argv)
{
	quakeparms_t parms = {0};
	double oldtime;
	static char basedir[] = ".";

	time_base = aar_time_us();
	if (argc > MAX_NUM_ARGVS)
		argc = MAX_NUM_ARGVS;
	COM_InitArgv(argc, argv);
	parms.argc = com_argc;
	parms.argv = com_argv;
	parms.basedir = basedir;
	parms.memsize = hunk_bytes();
	parms.membase = memalign(HUNK_ALIGN, (size_t)parms.memsize);
	if (!parms.membase)
		Sys_Error("Not enough memory for the hunk (%d bytes)\n", parms.memsize);

	isDedicated = COM_CheckParm("-dedicated") != 0;
	Host_Init(&parms);
	oldtime = Sys_FloatTime();
	while (!aar_should_stop()) {
		double newtime = Sys_FloatTime();
		double time = newtime - oldtime;
		if (time < 0.001) {
			aar_sleep_us(1000);
			continue;
		}
		Host_Frame(time > 0.1 && !cls.timedemo ? 0.1f : (float)time);
		oldtime = newtime;
	}
	Host_Shutdown();
	return 0;
}
