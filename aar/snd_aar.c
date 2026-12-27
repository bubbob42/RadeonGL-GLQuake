/*
 * snd_aar.c -- Quake DMA backend on aar_audio_open.
 * A busy fabric slot fails init; snd_dma.c then leaves the engine silent.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "quakedef.h"
#include <aar/app.h>

static volatile uint32_t *read_frame;
static volatile uint32_t *write_frame;
static int snd_opened;

qboolean SNDDMA_Init(void)
{
	aar_audio audio;
	int rc;

	if (COM_CheckParm("-nosound"))
		return false;

	memset(&audio, 0, sizeof audio);
	rc = aar_audio_open(22050, 2, &audio);
	if (rc == AAR_E_BUSY) {
		Con_Printf("S_Startup: audio busy, running silent.\n");
		return false;
	}
	if (rc != AAR_OK || !audio.samples || !audio.read_frame || !audio.write_frame ||
	    audio.frames < 2 || audio.channels != 2)
		return false;

	shm = &sn;
	shm->splitbuffer = false;
	shm->samplebits = 16;
	shm->channels = 2;
	shm->speed = (int)audio.rate;
	shm->samples = (int)audio.frames * shm->channels;
	shm->samplepos = 0;
	shm->submission_chunk = 1;
	shm->buffer = (unsigned char *)audio.samples;
	shm->soundalive = true;
	shm->gamealive = true;
	read_frame = audio.read_frame;
	write_frame = audio.write_frame;
	snd_opened = 1;
	return true;
}

int SNDDMA_GetDMAPos(void)
{
	int s;

	if (!snd_opened || !read_frame || !shm || shm->samples <= 0)
		return 0;
	/* mono samples, matching shm->samplepos */
	s = (int)(*read_frame * (uint32_t)shm->channels);
	s &= shm->samples - 1;
	return s;
}

void SNDDMA_Shutdown(void)
{
	if (!snd_opened)
		return;
	snd_opened = 0;
	read_frame = NULL;
	write_frame = NULL;
	aar_audio_close();
}

void SNDDMA_Submit(void)
{
	if (snd_opened && write_frame) {
		/* Publish PCM stores before advancing the producer frontier. */
		__sync_synchronize();
		*write_frame = (uint32_t)paintedtime;
		__sync_synchronize();
	}
	aar_yield();
}
