/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
// Sterownik OPL dla IC-705: programowy uklad OPL (DOSBox DBOPL, dbopl.c) bez SDL i bez watkow.
// DBOPL zamiast Nuked OPL3: ok. 12x mniej obliczen (pomiar callgrind: 12 mln vs 152 mln
// instrukcji na sekunde muzyki), Nuked zabieral wiekszosc procesora i gra zwalniala.
// Na podstawie chocolate-doom opl/opl_sdl.c (GPL-2.0+): ta sama obsluga kolejki wywolan
// i licznikow, ale probki generuje ic_music_mix() wolane z miksera dzwieku (sound_ic705.c).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "dbopl.h"
#include "opl.h"
#include "opl_internal.h"
#include "opl_queue.h"

#define MIXING_FREQ 48000

typedef struct
{
    unsigned int rate;
    unsigned int enabled;
    unsigned int value;
    uint64_t expire_time;
} opl_timer_t;

static opl_callback_queue_t *callback_queue;
static uint64_t current_time;
static int opl_paused;
static uint64_t pause_offset;
static Chip opl_chip;
static int opl_opl3mode;
static int register_num = 0;
static int running = 0;
static opl_timer_t timer1 = { 12500, 0, 0, 0 };
static opl_timer_t timer2 = { 3125, 0, 0, 0 };

static void AdvanceTime(unsigned int nsamples)
{
    opl_callback_t callback;
    void *callback_data;
    uint64_t us = ((uint64_t) nsamples * OPL_SECOND) / MIXING_FREQ;
    current_time += us;
    if (opl_paused) pause_offset += us;
    while (!OPL_Queue_IsEmpty(callback_queue)
        && current_time >= OPL_Queue_Peek(callback_queue) + pause_offset)
    {
        if (!OPL_Queue_Pop(callback_queue, &callback, &callback_data)) break;
        callback(callback_data);
    }
}

/* n ramek stereo int16 (przeplatane L,R) -- dodawane do out (z nasyceniem) */
void ic_music_mix(int *out_l, int *out_r, int n)
{
    static Bit32s tmp[2 * 512];
    if (!running) return;
    int filled = 0;
    while (filled < n)
    {
        uint64_t nsamples;
        if (opl_paused || OPL_Queue_IsEmpty(callback_queue))
            nsamples = n - filled;
        else
        {
            uint64_t next = OPL_Queue_Peek(callback_queue) + pause_offset;
            nsamples = next > current_time ? (next - current_time) * MIXING_FREQ : 0;
            nsamples = (nsamples + OPL_SECOND - 1) / OPL_SECOND;
            if (nsamples > (uint64_t)(n - filled)) nsamples = n - filled;
        }
        if (nsamples > 512) nsamples = 512;
        if (nsamples)
        {
            if (opl_opl3mode)
            {
                Chip__GenerateBlock3(&opl_chip, (Bitu) nsamples, tmp);
                for (unsigned i = 0; i < nsamples; i++)
                {
                    out_l[filled + i] += tmp[2 * i];
                    out_r[filled + i] += tmp[2 * i + 1];
                }
            }
            else
            {
                Chip__GenerateBlock2(&opl_chip, (Bitu) nsamples, tmp);
                for (unsigned i = 0; i < nsamples; i++)
                {
                    out_l[filled + i] += tmp[i];
                    out_r[filled + i] += tmp[i];
                }
            }
        }
        filled += (int) nsamples;
        AdvanceTime((unsigned) nsamples);
    }
}

static int OPL_IC_Init(unsigned int port_base)
{
    (void) port_base;
    opl_paused = 0;
    pause_offset = 0;
    callback_queue = OPL_Queue_Create();
    current_time = 0;
    DBOPL_InitTables();
    Chip__Chip(&opl_chip);
    Chip__Setup(&opl_chip, MIXING_FREQ);
    opl_opl3mode = 0;
    running = 1;
    return 1;
}

static void OPL_IC_Shutdown(void)
{
    running = 0;
    if (callback_queue) { OPL_Queue_Destroy(callback_queue); callback_queue = NULL; }
}

static unsigned int OPL_IC_PortRead(opl_port_t port)
{
    unsigned int result = 0;
    if (port == OPL_REGISTER_PORT_OPL3) return 0xff;
    if (timer1.enabled && current_time > timer1.expire_time) result |= 0xC0;
    if (timer2.enabled && current_time > timer2.expire_time) result |= 0xA0;
    return result;
}

static void OPLTimer_CalculateEndTime(opl_timer_t *timer)
{
    if (timer->enabled)
    {
        int tics = 0x100 - timer->value;
        timer->expire_time = current_time + ((uint64_t) tics * OPL_SECOND) / timer->rate;
    }
}

static void WriteRegister(unsigned int reg_num, unsigned int value)
{
    switch (reg_num)
    {
        case OPL_REG_TIMER1:
            timer1.value = value; OPLTimer_CalculateEndTime(&timer1); break;
        case OPL_REG_TIMER2:
            timer2.value = value; OPLTimer_CalculateEndTime(&timer2); break;
        case OPL_REG_TIMER_CTRL:
            if (value & 0x80) { timer1.enabled = 0; timer2.enabled = 0; }
            else
            {
                if ((value & 0x40) == 0) { timer1.enabled = (value & 0x01) != 0; OPLTimer_CalculateEndTime(&timer1); }
                if ((value & 0x20) == 0) { timer2.enabled = (value & 0x02) != 0; OPLTimer_CalculateEndTime(&timer2); }
            }
            break;
        case OPL_REG_NEW:
            opl_opl3mode = value & 0x01;
            /* fall through */
        default:
            Chip__WriteReg(&opl_chip, reg_num, (Bit8u) value);
            break;
    }
}

static void OPL_IC_PortWrite(opl_port_t port, unsigned int value)
{
    if (port == OPL_REGISTER_PORT) register_num = value;
    else if (port == OPL_REGISTER_PORT_OPL3) register_num = value | 0x100;
    else if (port == OPL_DATA_PORT) WriteRegister(register_num, value);
}

static void OPL_IC_SetCallback(uint64_t us, opl_callback_t callback, void *data)
{
    OPL_Queue_Push(callback_queue, callback, data, current_time - pause_offset + us);
}
static void OPL_IC_ClearCallbacks(void) { OPL_Queue_Clear(callback_queue); }
static void OPL_IC_Lock(void) { }
static void OPL_IC_Unlock(void) { }
static void OPL_IC_SetPaused(int paused) { opl_paused = paused; }
static void OPL_IC_AdjustCallbacks(float factor) { OPL_Queue_AdjustCallbacks(callback_queue, current_time, factor); }

opl_driver_t opl_ic705_driver =
{
    "IC-705", OPL_IC_Init, OPL_IC_Shutdown, OPL_IC_PortRead, OPL_IC_PortWrite,
    OPL_IC_SetCallback, OPL_IC_ClearCallbacks, OPL_IC_Lock, OPL_IC_Unlock,
    OPL_IC_SetPaused, OPL_IC_AdjustCallbacks,
};
