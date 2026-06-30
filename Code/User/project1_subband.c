#include <string.h>

#include "adc_api.h"
#include "dac_api.h"
#include "key_api.h"
#include "system.h"
#include "project1_subband.h"

#define PROJECT1_FRAME_LEN  ADC_SAMPLE_1024
#define PROJECT1_HAAR_LEVELS  3u
#define PROJECT1_HAAR_BANDS   8u

static unsigned int g_project1_mode = PROJECT1_SUBBAND_MODE_HAAR8_PR;

volatile unsigned long g_project1_ad_frame_count = 0;
volatile unsigned long g_project1_da_frame_count = 0;
volatile unsigned long g_project1_ad_error_count = 0;
volatile unsigned long g_project1_da_error_count = 0;
volatile unsigned long g_project1_key1_count = 0;
volatile unsigned long g_project1_key2_count = 0;
volatile unsigned long g_project1_key3_count = 0;
volatile unsigned long g_project1_transform_count = 0;
volatile unsigned int g_project1_recon_max_abs_err = 0;
volatile long g_project1_subband_sample[8] = {0};
volatile unsigned char g_project1_last_ad_flag = 0;
volatile unsigned char g_project1_last_da_flag = 0;

static int g_project1_haar_work[PROJECT1_FRAME_LEN];
static int g_project1_haar_temp[PROJECT1_FRAME_LEN];

static short g_ad_ch1[PROJECT1_FRAME_LEN];
static short g_ad_ch2[PROJECT1_FRAME_LEN];
static short g_ad_ch3[PROJECT1_FRAME_LEN];
static short g_ad_ch4[PROJECT1_FRAME_LEN];
static short g_ad_ch5[PROJECT1_FRAME_LEN];
static short g_ad_ch6[PROJECT1_FRAME_LEN];
static short g_ad_ch7[PROJECT1_FRAME_LEN];
static short g_ad_ch8[PROJECT1_FRAME_LEN];

static short g_da_ch1[PROJECT1_FRAME_LEN];
static short g_da_ch2[PROJECT1_FRAME_LEN];
static short g_da_ch3[PROJECT1_FRAME_LEN];
static short g_da_ch4[PROJECT1_FRAME_LEN];
static short g_da_ch5[PROJECT1_FRAME_LEN];
static short g_da_ch6[PROJECT1_FRAME_LEN];
static short g_da_ch7[PROJECT1_FRAME_LEN];
static short g_da_ch8[PROJECT1_FRAME_LEN];

void Project1_Subband_Init(void)
{
    unsigned int i;

    g_project1_mode = PROJECT1_SUBBAND_MODE_HAAR8_PR;
    g_project1_ad_frame_count = 0;
    g_project1_da_frame_count = 0;
    g_project1_ad_error_count = 0;
    g_project1_da_error_count = 0;
    g_project1_key1_count = 0;
    g_project1_key2_count = 0;
    g_project1_key3_count = 0;
    g_project1_transform_count = 0;
    g_project1_recon_max_abs_err = 0;
    g_project1_last_ad_flag = 0;
    g_project1_last_da_flag = 0;
    for (i = 0; i < PROJECT1_HAAR_BANDS; i++)
    {
        g_project1_subband_sample[i] = 0;
    }
}

void Project1_Subband_SetMode(unsigned int mode)
{
    if ((mode == PROJECT1_SUBBAND_MODE_BYPASS) ||
        (mode == PROJECT1_SUBBAND_MODE_HALF_GAIN) ||
        (mode == PROJECT1_SUBBAND_MODE_HAAR8_PR))
    {
        g_project1_mode = mode;
    }
}

unsigned int Project1_Subband_GetMode(void)
{
    return g_project1_mode;
}

static short Project1_SaturateShort(int value)
{
    if (value > 32767)
    {
        return 32767;
    }

    if (value < -32768)
    {
        return -32768;
    }

    return (short)value;
}

static void Project1_Haar8PerfectReconstruct(short *input, short *output, unsigned int len)
{
    unsigned int i;
    unsigned int level;
    unsigned int block_size;
    unsigned int half_size;
    unsigned int block;
    unsigned int band_len;
    unsigned int band;
    int a;
    int b;
    int y;
    int diff;
    unsigned int max_err;

    if ((len != PROJECT1_FRAME_LEN) || ((len & (PROJECT1_HAAR_BANDS - 1u)) != 0u))
    {
        for (i = 0; i < len; i++)
        {
            output[i] = input[i];
        }
        return;
    }

    for (i = 0; i < len; i++)
    {
        g_project1_haar_work[i] = input[i];
    }

    for (level = 0; level < PROJECT1_HAAR_LEVELS; level++)
    {
        block_size = len >> level;
        half_size = block_size >> 1;

        for (block = 0; block < len; block += block_size)
        {
            for (i = 0; i < half_size; i++)
            {
                a = g_project1_haar_work[block + 2u * i];
                b = g_project1_haar_work[block + 2u * i + 1u];
                g_project1_haar_temp[block + i] = a + b;
                g_project1_haar_temp[block + half_size + i] = a - b;
            }

            for (i = 0; i < block_size; i++)
            {
                g_project1_haar_work[block + i] = g_project1_haar_temp[block + i];
            }
        }
    }

    band_len = len / PROJECT1_HAAR_BANDS;
    for (band = 0; band < PROJECT1_HAAR_BANDS; band++)
    {
        g_project1_subband_sample[band] = g_project1_haar_work[band * band_len];
    }

    for (level = PROJECT1_HAAR_LEVELS; level > 0; level--)
    {
        block_size = len >> (level - 1u);
        half_size = block_size >> 1;

        for (block = 0; block < len; block += block_size)
        {
            for (i = 0; i < half_size; i++)
            {
                a = g_project1_haar_work[block + i];
                b = g_project1_haar_work[block + half_size + i];
                g_project1_haar_temp[block + 2u * i] = (a + b) / 2;
                g_project1_haar_temp[block + 2u * i + 1u] = (a - b) / 2;
            }

            for (i = 0; i < block_size; i++)
            {
                g_project1_haar_work[block + i] = g_project1_haar_temp[block + i];
            }
        }
    }

    max_err = 0;
    for (i = 0; i < len; i++)
    {
        y = g_project1_haar_work[i];
        output[i] = Project1_SaturateShort(y);
        diff = y - input[i];
        if (diff < 0)
        {
            diff = -diff;
        }
        if ((unsigned int)diff > max_err)
        {
            max_err = (unsigned int)diff;
        }
    }

    g_project1_recon_max_abs_err = max_err;
    g_project1_transform_count++;
}

void Project1_Subband_ProcessFrame(short *input, short *output, unsigned int len)
{
    unsigned int i;

    if ((input == 0) || (output == 0))
    {
        return;
    }

    if (g_project1_mode == PROJECT1_SUBBAND_MODE_BYPASS)
    {
        for (i = 0; i < len; i++)
        {
            output[i] = input[i];
        }
    }
    else if (g_project1_mode == PROJECT1_SUBBAND_MODE_HALF_GAIN)
    {
        for (i = 0; i < len; i++)
        {
            output[i] = (short)(input[i] / 2);
        }
    }
    else
    {
        Project1_Haar8PerfectReconstruct(input, output, len);
    }
}

static void Project1_CopyAdBuffers(void)
{
    if (AD_Ping_Pong == AD_BUFFER_PONG)
    {
        memcpy(g_ad_ch1, AD_CH1_Buf0, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch2, AD_CH2_Buf0, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch3, AD_CH3_Buf0, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch4, AD_CH4_Buf0, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch5, AD_CH5_Buf0, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch6, AD_CH6_Buf0, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch7, AD_CH7_Buf0, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch8, AD_CH8_Buf0, 2 * PROJECT1_FRAME_LEN);
    }
    else
    {
        memcpy(g_ad_ch1, AD_CH1_Buf1, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch2, AD_CH2_Buf1, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch3, AD_CH3_Buf1, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch4, AD_CH4_Buf1, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch5, AD_CH5_Buf1, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch6, AD_CH6_Buf1, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch7, AD_CH7_Buf1, 2 * PROJECT1_FRAME_LEN);
        memcpy(g_ad_ch8, AD_CH8_Buf1, 2 * PROJECT1_FRAME_LEN);
    }
}

static void Project1_ProcessAllChannels(void)
{
    Project1_Subband_ProcessFrame(g_ad_ch1, g_da_ch1, PROJECT1_FRAME_LEN);
    Project1_Subband_ProcessFrame(g_ad_ch2, g_da_ch2, PROJECT1_FRAME_LEN);
    Project1_Subband_ProcessFrame(g_ad_ch3, g_da_ch3, PROJECT1_FRAME_LEN);
    Project1_Subband_ProcessFrame(g_ad_ch4, g_da_ch4, PROJECT1_FRAME_LEN);
    Project1_Subband_ProcessFrame(g_ad_ch5, g_da_ch5, PROJECT1_FRAME_LEN);
    Project1_Subband_ProcessFrame(g_ad_ch6, g_da_ch6, PROJECT1_FRAME_LEN);
    Project1_Subband_ProcessFrame(g_ad_ch7, g_da_ch7, PROJECT1_FRAME_LEN);
    Project1_Subband_ProcessFrame(g_ad_ch8, g_da_ch8, PROJECT1_FRAME_LEN);
}

static void Project1_CopyDaBuffers(void)
{
    if (DA_Ping_Pong == DA_BUFFER_PONG)
    {
        memcpy(DA_CH1_Buf0, g_da_ch1, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH2_Buf0, g_da_ch2, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH3_Buf0, g_da_ch3, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH4_Buf0, g_da_ch4, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH5_Buf0, g_da_ch5, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH6_Buf0, g_da_ch6, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH7_Buf0, g_da_ch7, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH8_Buf0, g_da_ch8, 2 * PROJECT1_FRAME_LEN);
    }
    else
    {
        memcpy(DA_CH1_Buf1, g_da_ch1, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH2_Buf1, g_da_ch2, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH3_Buf1, g_da_ch3, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH4_Buf1, g_da_ch4, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH5_Buf1, g_da_ch5, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH6_Buf1, g_da_ch6, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH7_Buf1, g_da_ch7, 2 * PROJECT1_FRAME_LEN);
        memcpy(DA_CH8_Buf1, g_da_ch8, 2 * PROJECT1_FRAME_LEN);
    }
}

void Project1_Subband_Example(void)
{
    unsigned char flag_ad_done = 0;

    Sys_Init();
    Key_Init();
    Project1_Subband_Init();

    Adc_Init(ADC_50KHZ, ADC_SAMPLE_1024);
    Dac_Init(DAC_50KHZ, DAC_SAMPLE_1024, DAC_CHANNEL_ALL);

    Adc_Start();
    Dac_Start();

    while (1)
    {
        if (FLAG_AD != 0)
        {
            g_project1_last_ad_flag = FLAG_AD;
            FLAG_AD = 0;
            if (g_project1_last_ad_flag == 1)
            {
                flag_ad_done = 1;
                g_project1_ad_frame_count++;
                Project1_CopyAdBuffers();
                Project1_ProcessAllChannels();
            }
            else
            {
                g_project1_ad_error_count++;
            }
        }

        if ((FLAG_DA != 0) && (flag_ad_done == 1))
        {
            g_project1_last_da_flag = FLAG_DA;
            FLAG_DA = 0;
            if (g_project1_last_da_flag == 1)
            {
                flag_ad_done = 0;
                g_project1_da_frame_count++;
                Project1_CopyDaBuffers();
            }
            else
            {
                g_project1_da_error_count++;
            }
        }

        if (FLAG_KEY1 != 0)
        {
            FLAG_KEY1 = 0;
            g_project1_key1_count++;
            Project1_Subband_SetMode(PROJECT1_SUBBAND_MODE_BYPASS);
        }

        if (FLAG_KEY2 != 0)
        {
            FLAG_KEY2 = 0;
            g_project1_key2_count++;
            Project1_Subband_SetMode(PROJECT1_SUBBAND_MODE_HALF_GAIN);
        }

        if (FLAG_KEY3 != 0)
        {
            FLAG_KEY3 = 0;
            g_project1_key3_count++;
            Project1_Subband_SetMode(PROJECT1_SUBBAND_MODE_HAAR8_PR);
            Adc_Start();
            Dac_Start();
        }

        if (FLAG_KEY4 != 0)
        {
            FLAG_KEY4 = 0;
            Adc_Stop();
            Dac_Stop();
        }
    }
}
