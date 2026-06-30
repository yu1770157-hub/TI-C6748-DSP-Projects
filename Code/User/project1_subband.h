#ifndef _PROJECT1_SUBBAND_H_
#define _PROJECT1_SUBBAND_H_

#define PROJECT1_SUBBAND_MODE_BYPASS     0u
#define PROJECT1_SUBBAND_MODE_HALF_GAIN  1u
#define PROJECT1_SUBBAND_MODE_HAAR8_PR   2u

void Project1_Subband_Init(void);
void Project1_Subband_SetMode(unsigned int mode);
unsigned int Project1_Subband_GetMode(void);
void Project1_Subband_ProcessFrame(short *input, short *output, unsigned int len);
void Project1_Subband_Example(void);

extern volatile unsigned long g_project1_ad_frame_count;
extern volatile unsigned long g_project1_da_frame_count;
extern volatile unsigned long g_project1_ad_error_count;
extern volatile unsigned long g_project1_da_error_count;
extern volatile unsigned long g_project1_key1_count;
extern volatile unsigned long g_project1_key2_count;
extern volatile unsigned long g_project1_key3_count;
extern volatile unsigned long g_project1_transform_count;
extern volatile unsigned int g_project1_recon_max_abs_err;
extern volatile long g_project1_subband_sample[8];
extern volatile unsigned char g_project1_last_ad_flag;
extern volatile unsigned char g_project1_last_da_flag;

#endif
