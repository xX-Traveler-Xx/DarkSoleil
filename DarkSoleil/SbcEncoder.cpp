#include "SbcEncoder.h"
#include <cstring>
#include <cstddef>
#include <cstdint>

// Эталонный SBC-энкодер Bluedroid (копия из BTstack, 3rd-party/bluedroid/encoder).
// Copyright (C) 1999-2012 Broadcom Corporation.
// Licensed under the Apache License, Version 2.0 (http://www.apache.org/licenses/LICENSE-2.0).
// Distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND.
// Изменения для DarkSoleil: файлы склеены в один, убраны комментарии,
// локальные #include и слово register; код обёрнут в namespace.

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif

namespace ds_sbc {

// ----- bluedroid/encoder/include/sbc_types.h -----


#ifndef SBC_TYPES_H
#define SBC_TYPES_H

#ifdef BUILDCFG
#endif

#if 0

typedef short SINT16;
typedef long SINT32;

#if (SBC_IPAQ_OPT == TRUE)

#if (SBC_FOR_EMBEDDED_LINUX == TRUE)
typedef long long SINT64;
#else
typedef __int64 SINT64;
#endif

#elif (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE) || (SBC_IS_64_MULT_IN_IDCT == TRUE)

#if (SBC_FOR_EMBEDDED_LINUX == TRUE)
typedef long long SINT64;
#else
typedef __int64 SINT64;
#endif

#endif
#else
typedef int8_t SINT8;
typedef int16_t SINT16;
typedef int32_t SINT32;
typedef int64_t SINT64;
typedef uint8_t  UINT8;
typedef uint16_t UINT16;
typedef uint32_t UINT32;
typedef uint64_t UINT64;

#endif

#define SBC_API
#define abs32(x) ( (x >= 0) ? x : (-x) )

#endif

// ----- bluedroid/encoder/include/sbc_encoder.h -----


#ifndef SBC_ENCODER_H
#define SBC_ENCODER_H

#define ENCODER_VERSION "0025"

#ifdef BUILDCFG
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef TRUE
#define TRUE (!FALSE)
#endif

#define SBC_NO_PCM_CPY_OPTION TRUE

#define SBC_MAX_NUM_OF_SUBBANDS 8
#define SBC_MAX_NUM_OF_CHANNELS 2
#define SBC_MAX_NUM_OF_BLOCKS   16

#define SBC_LOUDNESS    0
#define SBC_SNR 1

#define SUB_BANDS_8 8
#define SUB_BANDS_4 4

#define SBC_sf16000 0
#define SBC_sf32000 1
#define SBC_sf44100 2
#define SBC_sf48000 3

#define SBC_MONO    0
#define SBC_DUAL    1
#define SBC_STEREO  2
#define SBC_JOINT_STEREO    3

#define SBC_BLOCK_0 4
#define SBC_BLOCK_1 8
#define SBC_BLOCK_2 12
#define SBC_BLOCK_3 16

#define SBC_NULL    0

#ifndef SBC_MAX_NUM_FRAME
#define SBC_MAX_NUM_FRAME 1
#endif

#ifndef SBC_DSP_OPT
#define SBC_DSP_OPT FALSE
#endif

#ifndef SBC_USE_ARM_PRAGMA
#define SBC_USE_ARM_PRAGMA FALSE
#endif

#ifndef SBC_ARM_ASM_OPT
#define SBC_ARM_ASM_OPT FALSE
#endif

#ifndef SBC_GHS_COMPILER
#define SBC_GHS_COMPILER FALSE
#endif

#ifndef SBC_ARM_COMPILER
#define SBC_ARM_COMPILER TRUE
#endif

#ifndef SBC_IPAQ_OPT
#define SBC_IPAQ_OPT TRUE
#endif

#ifndef SBC_IS_64_MULT_IN_WINDOW_ACCU
#define SBC_IS_64_MULT_IN_WINDOW_ACCU  FALSE
#endif

#ifndef SBC_IS_64_MULT_IN_IDCT
#define SBC_IS_64_MULT_IN_IDCT  FALSE
#endif

#ifndef SBC_IS_64_MULT_IN_QUANTIZER
#define SBC_IS_64_MULT_IN_QUANTIZER  TRUE
#endif

#ifndef SBC_FAST_DCT
#define SBC_FAST_DCT  TRUE
#endif

#ifndef SBC_JOINT_STE_INCLUDED
#define SBC_JOINT_STE_INCLUDED TRUE
#endif

#ifndef SBC_NO_PCM_CPY_OPTION
#define SBC_NO_PCM_CPY_OPTION FALSE
#endif

#define MINIMUM_ENC_VX_BUFFER_SIZE (8*10*2)
#ifndef ENC_VX_BUFFER_SIZE
#define ENC_VX_BUFFER_SIZE (MINIMUM_ENC_VX_BUFFER_SIZE + 64)

#endif

#ifndef SBC_FOR_EMBEDDED_LINUX
#define SBC_FOR_EMBEDDED_LINUX FALSE
#endif

#define SBC_BLK (SBC_MAX_NUM_OF_CHANNELS * SBC_MAX_NUM_OF_SUBBANDS)

typedef struct SBC_ENC_PARAMS_TAG
{
    SINT16 s16SamplingFreq;
    SINT16 s16ChannelMode;
    SINT16 s16NumOfSubBands;
    SINT16 s16NumOfChannels;
    SINT16 s16NumOfBlocks;
    SINT16 s16AllocationMethod;
    SINT16 s16BitPool;

    UINT8   u8NumPacketToEncode;
#if (SBC_JOINT_STE_INCLUDED == TRUE)
    SINT16 as16Join[SBC_MAX_NUM_OF_SUBBANDS];
#endif

    SINT16 s16MaxBitNeed;
    SINT16 as16ScaleFactor[SBC_MAX_NUM_OF_CHANNELS*SBC_MAX_NUM_OF_SUBBANDS];

    SINT16 *ps16NextPcmBuffer;
#if (SBC_NO_PCM_CPY_OPTION == TRUE)
    SINT16 *ps16PcmBuffer;
#else
    SINT16 as16PcmBuffer[SBC_MAX_NUM_FRAME*SBC_MAX_NUM_OF_BLOCKS * SBC_MAX_NUM_OF_CHANNELS * SBC_MAX_NUM_OF_SUBBANDS];
#endif

    SINT16  s16ScartchMemForBitAlloc[16];

    SINT32  s32SbBuffer[SBC_MAX_NUM_OF_CHANNELS * SBC_MAX_NUM_OF_SUBBANDS * SBC_MAX_NUM_OF_BLOCKS];

    SINT16 as16Bits[SBC_MAX_NUM_OF_CHANNELS*SBC_MAX_NUM_OF_SUBBANDS];

    UINT8  *pu8Packet;
    UINT8  *pu8NextPacket;
    UINT16 FrameHeader;
    UINT16 u16PacketLength;

    UINT8  mSBCEnabled;

    SINT32 s32DCTY[16];
    SINT32 s32X[ENC_VX_BUFFER_SIZE/2];
    SINT16 *s16X;
    SINT16 ShiftCounter;

    SINT16 EncMaxShiftCounter;

}SBC_ENC_PARAMS;

SBC_API extern void SBC_Encoder(SBC_ENC_PARAMS *strEncParams);
SBC_API extern void SBC_Encoder_Init(SBC_ENC_PARAMS *strEncParams);
#endif

// ----- bluedroid/encoder/include/sbc_enc_func_declare.h -----


#ifndef SBC_FUNCDECLARE_H
#define SBC_FUNCDECLARE_H

#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == FALSE)
extern const SINT16 gas32CoeffFor4SBs[];
extern const SINT16 gas32CoeffFor8SBs[];
#else
extern const SINT32 gas32CoeffFor4SBs[];
extern const SINT32 gas32CoeffFor8SBs[];
#endif

extern void sbc_enc_bit_alloc_mono(SBC_ENC_PARAMS *CodecParams);
extern void sbc_enc_bit_alloc_ste(SBC_ENC_PARAMS *CodecParams);

extern void SbcAnalysisInit (SBC_ENC_PARAMS *CodecParams);

extern void SbcAnalysisFilter4(SBC_ENC_PARAMS *strEncParams);
extern void SbcAnalysisFilter8(SBC_ENC_PARAMS *strEncParams);

extern void SBC_FastIDCT8 (SINT32 *pInVect, SINT32 *pOutVect);
extern void SBC_FastIDCT4 (SINT32 *x0, SINT32 *pOutVect);

extern void EncPacking(SBC_ENC_PARAMS *strEncParams);
extern void EncQuantizer(SBC_ENC_PARAMS *);
#if (SBC_DSP_OPT==TRUE)
    SINT32 SBC_Multiply_32_16_Simplified(SINT32 s32In2Temp,SINT32 s32In1Temp);
#endif
#endif


// ----- bluedroid/encoder/include/sbc_dct.h -----


#ifndef SBC_DCT_H
#define SBC_DCT_H

#if (SBC_ARM_ASM_OPT==TRUE)
#define SBC_MULT_32_16_SIMPLIFIED(s16In2, s32In1, s32OutLow)					\
{																			    \
    __asm																		\
{																				\
    MUL s32OutLow,(SINT32)s16In2, (s32In1>>15)        \
}																				\
}
#else
#if (SBC_DSP_OPT==TRUE)
#define SBC_MULT_32_16_SIMPLIFIED(s16In2, s32In1 , s32OutLow) s32OutLow = SBC_Multiply_32_16_Simplified((SINT32)s16In2,s32In1);
#else
#if (SBC_IPAQ_OPT==TRUE)

#define SBC_MULT_32_16_SIMPLIFIED(s16In2, s32In1 , s32OutLow) s32OutLow=(SINT32)(((SINT64)s16In2*(SINT64)s32In1)>>15);
#if (SBC_IS_64_MULT_IN_IDCT == TRUE)
#define SBC_MULT_32_32(s32In2, s32In1, s32OutLow)                           \
{                                                                           \
    s64Temp = ((SINT64) s32In2) * ((SINT64) s32In1)>>31;            \
    s32OutLow = (SINT32) s64Temp;                                                    \
}
#endif
#else
#define SBC_MULT_32_16_SIMPLIFIED(s16In2, s32In1 , s32OutLow)                   \
{                                                                               \
    s32In1Temp = s32In1;                                                        \
    s32In2Temp = (SINT32)s16In2;                                                \
                                                                                \
                                  \
    if (s32In1Temp < 0)                                                         \
    {                                                                           \
        s32In1Temp ^= 0xFFFFFFFF;                                               \
        s32In1Temp++;                                                           \
        s32OutLow  = (s32In2Temp * (s32In1Temp >> 16));                         \
        s32OutLow += (( s32In2Temp * (s32In1Temp & 0xFFFF)) >> 16);             \
        s32OutLow ^= 0xFFFFFFFF;                                                \
        s32OutLow++;                                                            \
    }                                                                           \
    else                                                                        \
    {                                                                           \
        s32OutLow  = (s32In2Temp * (s32In1Temp >> 16));                         \
        s32OutLow += (( s32In2Temp * (s32In1Temp & 0xFFFF)) >> 16);             \
    }                                                                           \
    s32OutLow <<= 1;                                                            \
}
#if (SBC_IS_64_MULT_IN_IDCT == TRUE)
#define SBC_MULT_64(s32In1, s32In2, s32OutLow, s32OutHi)  \
{\
        s32OutLow=(SINT32)(((SINT64)s32In1*(SINT64)s32In2)& 0x00000000FFFFFFFF);\
        s32OutHi=(SINT32)(((SINT64)s32In1*(SINT64)s32In2)>>32);\
}
#define SBC_MULT_32_32(s32In2, s32In1, s32OutLow)                           \
{                                                                           \
    s32HiTemp = 0;                                                          \
    SBC_MULT_64(s32In2,s32In1 , s32OutLow, s32HiTemp);                      \
    s32OutLow   = (((s32OutLow>>15)&0x1FFFF) | (s32HiTemp << 17));          \
}
#endif

#endif
#endif
#endif

#endif

// ----- bluedroid/encoder/srce/sbc_enc_coeffs.c -----

#if (SBC_ARM_ASM_OPT==FALSE && SBC_IPAQ_OPT==FALSE)
#if (SBC_IS_64_MULT_IN_WINDOW_ACCU ==  FALSE)

const SINT16 gas32CoeffFor4SBs[] =
{
    (SINT16)((SINT32)0x00000000 >> 16),	(SINT16)0x00000000,
	(SINT16)((SINT32)0x001194E6 >> 16),	(SINT16)0x001194E6,
	(SINT16)((SINT32)0x0030E2D3 >> 16),	(SINT16)0x0030E2D3,
	(SINT16)((SINT32)0x00599403 >> 16),	(SINT16)0x00599403,
	(SINT16)((SINT32)0x007DBCC8 >> 16),	(SINT16)0x007DBCC8,
	(SINT16)((SINT32)0x007F88E4 >> 16),	(SINT16)0x007F88E4,
	(SINT16)((SINT32)0x003D239B >> 16),	(SINT16)0x003D239B,
	(SINT16)((SINT32)0xFF9BB9D5 >> 16),	(SINT16)0xFF9BB9D5,

	(SINT16)((SINT32)0x01659F45 >> 16),	(SINT16)0x01659F45,
	(SINT16)((SINT32)0x029DBAA3 >> 16),	(SINT16)0x029DBAA3,
	(SINT16)((SINT32)0x03B23341 >> 16),	(SINT16)0x03B23341,
	(SINT16)((SINT32)0x041EEE40 >> 16),	(SINT16)0x041EEE40,
	(SINT16)((SINT32)0x034FEE2C >> 16),	(SINT16)0x034FEE2C,
	(SINT16)((SINT32)0x00C8F2BC >> 16),	(SINT16)0x00C8F2BC,
	(SINT16)((SINT32)0xFC4F91D4 >> 16),	(SINT16)0xFC4F91D4,
	(SINT16)((SINT32)0xF60FAF37 >> 16),	(SINT16)0xF60FAF37,

	(SINT16)((SINT32)0x115B1ED2 >> 16),	(SINT16)0x115B1ED2,
	(SINT16)((SINT32)0x18F55C90 >> 16),	(SINT16)0x18F55C90,
	(SINT16)((SINT32)0x1F91CA46 >> 16),	(SINT16)0x1F91CA46,
	(SINT16)((SINT32)0x2412F251 >> 16),	(SINT16)0x2412F251,
	(SINT16)((SINT32)0x25AC1FF2 >> 16),	(SINT16)0x25AC1FF2,
	(SINT16)((SINT32)0x2412F251 >> 16),	(SINT16)0x2412F251,
	(SINT16)((SINT32)0x1F91CA46 >> 16),	(SINT16)0x1F91CA46,
	(SINT16)((SINT32)0x18F55C90 >> 16),	(SINT16)0x18F55C90,

	(SINT16)((SINT32)0xEEA4E12E >> 16),	(SINT16)0xEEA4E12E,
	(SINT16)((SINT32)0xF60FAF37 >> 16),	(SINT16)0xF60FAF37,
	(SINT16)((SINT32)0xFC4F91D4 >> 16),	(SINT16)0xFC4F91D4,
	(SINT16)((SINT32)0x00C8F2BC >> 16),	(SINT16)0x00C8F2BC,
	(SINT16)((SINT32)0x034FEE2C >> 16),	(SINT16)0x034FEE2C,
	(SINT16)((SINT32)0x041EEE40 >> 16),	(SINT16)0x041EEE40,
	(SINT16)((SINT32)0x03B23341 >> 16),	(SINT16)0x03B23341,
	(SINT16)((SINT32)0x029DBAA3 >> 16),	(SINT16)0x029DBAA3,

	(SINT16)((SINT32)0xFE9A60BB >> 16),	(SINT16)0xFE9A60BB,
	(SINT16)((SINT32)0xFF9BB9D5 >> 16),	(SINT16)0xFF9BB9D5,
	(SINT16)((SINT32)0x003D239B >> 16),	(SINT16)0x003D239B,
	(SINT16)((SINT32)0x007F88E4 >> 16),	(SINT16)0x007F88E4,
	(SINT16)((SINT32)0x007DBCC8 >> 16),	(SINT16)0x007DBCC8,
	(SINT16)((SINT32)0x00599403 >> 16),	(SINT16)0x00599403,
	(SINT16)((SINT32)0x0030E2D3 >> 16),	(SINT16)0x0030E2D3,
	(SINT16)((SINT32)0x001194E6 >> 16),	(SINT16)0x001194E6
};

const SINT16 gas32CoeffFor8SBs[] =
{
    (SINT16)((SINT32)0x00000000 >>16),	(SINT16)0x00000000,
	(SINT16)((SINT32)0x00052173 >>16),	(SINT16)0x00052173,
	(SINT16)((SINT32)0x000B3F71 >>16),	(SINT16)0x000B3F71,
	(SINT16)((SINT32)0x00122C7D >>16),	(SINT16)0x00122C7D,
	(SINT16)((SINT32)0x001AFF89 >>16),	(SINT16)0x001AFF89,
	(SINT16)((SINT32)0x00255A62 >>16),	(SINT16)0x00255A62,
	(SINT16)((SINT32)0x003060F4 >>16),	(SINT16)0x003060F4,
	(SINT16)((SINT32)0x003A72E7 >>16),	(SINT16)0x003A72E7,

	(SINT16)((SINT32)0x0041EC6A >>16),	(SINT16)0x0041EC6A,
	(SINT16)((SINT32)0x0044EF48 >>16),	(SINT16)0x0044EF48,
	(SINT16)((SINT32)0x00415B75 >>16),	(SINT16)0x00415B75,
	(SINT16)((SINT32)0x0034F8B6 >>16),	(SINT16)0x0034F8B6,
	(SINT16)((SINT32)0x001D8FD2 >>16),	(SINT16)0x001D8FD2,
	(SINT16)((SINT32)0xFFFA2413 >>16),	(SINT16)0xFFFA2413,
	(SINT16)((SINT32)0xFFC9F10E >>16),	(SINT16)0xFFC9F10E,
	(SINT16)((SINT32)0xFF8D6793 >>16),	(SINT16)0xFF8D6793,

	(SINT16)((SINT32)0x00B97348 >>16),	(SINT16)0x00B97348,
	(SINT16)((SINT32)0x01071B96 >>16),	(SINT16)0x01071B96,
	(SINT16)((SINT32)0x0156B3CA >>16),	(SINT16)0x0156B3CA,
	(SINT16)((SINT32)0x01A1B38B >>16),	(SINT16)0x01A1B38B,
	(SINT16)((SINT32)0x01E0224C >>16),	(SINT16)0x01E0224C,
	(SINT16)((SINT32)0x0209291F >>16),	(SINT16)0x0209291F,
	(SINT16)((SINT32)0x02138653 >>16),	(SINT16)0x02138653,
	(SINT16)((SINT32)0x01F5F424 >>16),	(SINT16)0x01F5F424,

	(SINT16)((SINT32)0x01A7ECEF >>16),	(SINT16)0x01A7ECEF,
	(SINT16)((SINT32)0x01223EBA >>16),	(SINT16)0x01223EBA,
	(SINT16)((SINT32)0x005FD0FF >>16),	(SINT16)0x005FD0FF,
	(SINT16)((SINT32)0xFF5EEB73 >>16),	(SINT16)0xFF5EEB73,
	(SINT16)((SINT32)0xFE20435D >>16),	(SINT16)0xFE20435D,
	(SINT16)((SINT32)0xFCA86E7E >>16),	(SINT16)0xFCA86E7E,
	(SINT16)((SINT32)0xFAFF95FC >>16),	(SINT16)0xFAFF95FC,
	(SINT16)((SINT32)0xF9312891 >>16),	(SINT16)0xF9312891,

	(SINT16)((SINT32)0x08B4307A >>16),	(SINT16)0x08B4307A,
	(SINT16)((SINT32)0x0A9F3E9A >>16),	(SINT16)0x0A9F3E9A,
	(SINT16)((SINT32)0x0C7D59B6 >>16),	(SINT16)0x0C7D59B6,
	(SINT16)((SINT32)0x0E3BB16F >>16),	(SINT16)0x0E3BB16F,
	(SINT16)((SINT32)0x0FC721F9 >>16),	(SINT16)0x0FC721F9,
	(SINT16)((SINT32)0x110ECEF0 >>16),	(SINT16)0x110ECEF0,
	(SINT16)((SINT32)0x120435FA >>16),	(SINT16)0x120435FA,
	(SINT16)((SINT32)0x129C226F >>16),	(SINT16)0x129C226F,

	(SINT16)((SINT32)0x12CF6C75 >>16),	(SINT16)0x12CF6C75,
	(SINT16)((SINT32)0x129C226F >>16),	(SINT16)0x129C226F,
	(SINT16)((SINT32)0x120435FA >>16),	(SINT16)0x120435FA,
	(SINT16)((SINT32)0x110ECEF0 >>16),	(SINT16)0x110ECEF0,
	(SINT16)((SINT32)0x0FC721F9 >>16),	(SINT16)0x0FC721F9,
	(SINT16)((SINT32)0x0E3BB16F >>16),	(SINT16)0x0E3BB16F,
	(SINT16)((SINT32)0x0C7D59B6 >>16),	(SINT16)0x0C7D59B6,
	(SINT16)((SINT32)0x0A9F3E9A >>16),	(SINT16)0x0A9F3E9A,

	(SINT16)((SINT32)0xF74BCF86 >>16),	(SINT16)0xF74BCF86,
	(SINT16)((SINT32)0xF9312891 >>16),	(SINT16)0xF9312891,
	(SINT16)((SINT32)0xFAFF95FC >>16),	(SINT16)0xFAFF95FC,
	(SINT16)((SINT32)0xFCA86E7E >>16),	(SINT16)0xFCA86E7E,
	(SINT16)((SINT32)0xFE20435D >>16),	(SINT16)0xFE20435D,
	(SINT16)((SINT32)0xFF5EEB73 >>16),	(SINT16)0xFF5EEB73,
	(SINT16)((SINT32)0x005FD0FF >>16),	(SINT16)0x005FD0FF,
	(SINT16)((SINT32)0x01223EBA >>16),	(SINT16)0x01223EBA,

	(SINT16)((SINT32)0x01A7ECEF >>16),	(SINT16)0x01A7ECEF,
	(SINT16)((SINT32)0x01F5F424 >>16),	(SINT16)0x01F5F424,
	(SINT16)((SINT32)0x02138653 >>16),	(SINT16)0x02138653,
	(SINT16)((SINT32)0x0209291F >>16),	(SINT16)0x0209291F,
	(SINT16)((SINT32)0x01E0224C >>16),	(SINT16)0x01E0224C,
	(SINT16)((SINT32)0x01A1B38B >>16),	(SINT16)0x01A1B38B,
	(SINT16)((SINT32)0x0156B3CA >>16),	(SINT16)0x0156B3CA,
	(SINT16)((SINT32)0x01071B96 >>16),	(SINT16)0x01071B96,

	(SINT16)((SINT32)0xFF468CB8 >>16),	(SINT16)0xFF468CB8,
	(SINT16)((SINT32)0xFF8D6793 >>16),	(SINT16)0xFF8D6793,
	(SINT16)((SINT32)0xFFC9F10E >>16),	(SINT16)0xFFC9F10E,
	(SINT16)((SINT32)0xFFFA2413 >>16),	(SINT16)0xFFFA2413,
	(SINT16)((SINT32)0x001D8FD2 >>16),	(SINT16)0x001D8FD2,
	(SINT16)((SINT32)0x0034F8B6 >>16),	(SINT16)0x0034F8B6,
	(SINT16)((SINT32)0x00415B75 >>16),	(SINT16)0x00415B75,
	(SINT16)((SINT32)0x0044EF48 >>16),	(SINT16)0x0044EF48,

	(SINT16)((SINT32)0x0041EC6A >>16),	(SINT16)0x0041EC6A,
	(SINT16)((SINT32)0x003A72E7 >>16),	(SINT16)0x003A72E7,
	(SINT16)((SINT32)0x003060F4 >>16),	(SINT16)0x003060F4,
	(SINT16)((SINT32)0x00255A62 >>16),	(SINT16)0x00255A62,
	(SINT16)((SINT32)0x001AFF89 >>16),	(SINT16)0x001AFF89,
	(SINT16)((SINT32)0x00122C7D >>16),	(SINT16)0x00122C7D,
	(SINT16)((SINT32)0x000B3F71 >>16),	(SINT16)0x000B3F71,
	(SINT16)((SINT32)0x00052173 >>16),	(SINT16)0x00052173
};

#else

const SINT32 gas32CoeffFor4SBs[] =
{
    (SINT32)0x00000000,
	(SINT32)0x001194E6,
	(SINT32)0x0030E2D3,
	(SINT32)0x00599403,
	(SINT32)0x007DBCC8,
	(SINT32)0x007F88E4,
	(SINT32)0x003D239B,
	(SINT32)0xFF9BB9D5,

	(SINT32)0x01659F45,
	(SINT32)0x029DBAA3,
	(SINT32)0x03B23341,
	(SINT32)0x041EEE40,
	(SINT32)0x034FEE2C,
	(SINT32)0x00C8F2BC,
	(SINT32)0xFC4F91D4,
	(SINT32)0xF60FAF37,

	(SINT32)0x115B1ED2,
	(SINT32)0x18F55C90,
	(SINT32)0x1F91CA46,
	(SINT32)0x2412F251,
	(SINT32)0x25AC1FF2,
	(SINT32)0x2412F251,
	(SINT32)0x1F91CA46,
	(SINT32)0x18F55C90,

	(SINT32)0xEEA4E12E,
	(SINT32)0xF60FAF37,
	(SINT32)0xFC4F91D4,
	(SINT32)0x00C8F2BC,
	(SINT32)0x034FEE2C,
	(SINT32)0x041EEE40,
	(SINT32)0x03B23341,
	(SINT32)0x029DBAA3,

	(SINT32)0xFE9A60BB,
	(SINT32)0xFF9BB9D5,
	(SINT32)0x003D239B,
	(SINT32)0x007F88E4,
	(SINT32)0x007DBCC8,
	(SINT32)0x00599403,
	(SINT32)0x0030E2D3,
	(SINT32)0x001194E6
};

const SINT32 gas32CoeffFor8SBs[] =
{
    (SINT32)0x00000000,
	(SINT32)0x00052173,
	(SINT32)0x000B3F71,
	(SINT32)0x00122C7D,
	(SINT32)0x001AFF89,
	(SINT32)0x00255A62,
	(SINT32)0x003060F4,
	(SINT32)0x003A72E7,

	(SINT32)0x0041EC6A,
	(SINT32)0x0044EF48,
	(SINT32)0x00415B75,
	(SINT32)0x0034F8B6,
	(SINT32)0x001D8FD2,
	(SINT32)0xFFFA2413,
	(SINT32)0xFFC9F10E,
	(SINT32)0xFF8D6793,

	(SINT32)0x00B97348,
	(SINT32)0x01071B96,
	(SINT32)0x0156B3CA,
	(SINT32)0x01A1B38B,
	(SINT32)0x01E0224C,
	(SINT32)0x0209291F,
	(SINT32)0x02138653,
	(SINT32)0x01F5F424,

	(SINT32)0x01A7ECEF,
	(SINT32)0x01223EBA,
	(SINT32)0x005FD0FF,
	(SINT32)0xFF5EEB73,
	(SINT32)0xFE20435D,
	(SINT32)0xFCA86E7E,
	(SINT32)0xFAFF95FC,
	(SINT32)0xF9312891,

	(SINT32)0x08B4307A,
	(SINT32)0x0A9F3E9A,
	(SINT32)0x0C7D59B6,
	(SINT32)0x0E3BB16F,
	(SINT32)0x0FC721F9,
	(SINT32)0x110ECEF0,
	(SINT32)0x120435FA,
	(SINT32)0x129C226F,

	(SINT32)0x12CF6C75,
	(SINT32)0x129C226F,
	(SINT32)0x120435FA,
	(SINT32)0x110ECEF0,
	(SINT32)0x0FC721F9,
	(SINT32)0x0E3BB16F,
	(SINT32)0x0C7D59B6,
	(SINT32)0x0A9F3E9A,

	(SINT32)0xF74BCF86,
	(SINT32)0xF9312891,
	(SINT32)0xFAFF95FC,
	(SINT32)0xFCA86E7E,
	(SINT32)0xFE20435D,
	(SINT32)0xFF5EEB73,
	(SINT32)0x005FD0FF,
	(SINT32)0x01223EBA,

	(SINT32)0x01A7ECEF,
	(SINT32)0x01F5F424,
	(SINT32)0x02138653,
	(SINT32)0x0209291F,
	(SINT32)0x01E0224C,
	(SINT32)0x01A1B38B,
	(SINT32)0x0156B3CA,
	(SINT32)0x01071B96,

	(SINT32)0xFF468CB8,
	(SINT32)0xFF8D6793,
	(SINT32)0xFFC9F10E,
	(SINT32)0xFFFA2413,
	(SINT32)0x001D8FD2,
	(SINT32)0x0034F8B6,
	(SINT32)0x00415B75,
	(SINT32)0x0044EF48,

	(SINT32)0x0041EC6A,
	(SINT32)0x003A72E7,
	(SINT32)0x003060F4,
	(SINT32)0x00255A62,
	(SINT32)0x001AFF89,
	(SINT32)0x00122C7D,
	(SINT32)0x000B3F71,
	(SINT32)0x00052173
};

#endif
#endif


// ----- bluedroid/encoder/srce/sbc_dct_coeffs.c -----

#if (SBC_FAST_DCT == FALSE)
const SINT16 gas16AnalDCTcoeff4[] =
{
	(SINT16)(0.7071*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(0.9239*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(0.0000*32768),
	(SINT16)(-0.3827*32768),

	(SINT16)(-0.7071*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(0.3827*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(-0.0000*32768),
	(SINT16)(0.9239*32768),

	(SINT16)(-0.7071*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(-0.3827*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(0.0000*32768),
	(SINT16)(-0.9239*32768),

	(SINT16)(0.7071*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(-0.9239*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(-0.0000*32768),
	(SINT16)(0.3827*32768)
};

const SINT16 gas16AnalDCTcoeff8[] =
{
	(SINT16)(0.7071*32768),
	(SINT16)(0.8315*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(0.9808*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(0.9808*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(0.8315*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(0.5556*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(0.1951*32768),
	(SINT16)(0.0000*32768),
	(SINT16)(-0.1951*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(-0.5556*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(-0.1951*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(0.8315*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(0.8315*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(-0.1951*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(-0.9808*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(-0.5556*32768),
	(SINT16)(-0.0000*32768),
	(SINT16)(0.5556*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(0.9808*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(-0.9808*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(0.5556*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(0.5556*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(-0.9808*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(0.1951*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(0.8315*32768),
	(SINT16)(0.0000*32768),
	(SINT16)(-0.8315*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(-0.1951*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(-0.5556*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(0.1951*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(0.1951*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(-0.5556*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(0.8315*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(-0.9808*32768),
	(SINT16)(-0.0000*32768),
	(SINT16)(0.9808*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(-0.8315*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(0.5556*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(-0.1951*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(-0.1951*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(0.5556*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(-0.8315*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(0.9808*32768),
	(SINT16)(0.0000*32768),
	(SINT16)(-0.9808*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(0.8315*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(0.9808*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(-0.5556*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(-0.5556*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(0.9808*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(-0.1951*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(-0.8315*32768),
	(SINT16)(-0.0000*32768),
	(SINT16)(0.8315*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(0.1951*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(0.1951*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(-0.8315*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(-0.8315*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(0.1951*32768),
	(SINT16)(-0.7071*32768),
	(SINT16)(0.9808*32768),
	(SINT16)(-0.9239*32768),
	(SINT16)(0.5556*32768),
	(SINT16)(-0.0000*32768),
	(SINT16)(-0.5556*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(-0.9808*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(-0.8315*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(-0.9808*32768),
	(SINT16)(1.0000*32767),
	(SINT16)(-0.9808*32768),
	(SINT16)(0.9239*32768),
	(SINT16)(-0.8315*32768),
	(SINT16)(0.7071*32768),
	(SINT16)(-0.5556*32768),
	(SINT16)(0.3827*32768),
	(SINT16)(-0.1951*32768),
	(SINT16)(-0.0000*32768),
	(SINT16)(0.1951*32768),
	(SINT16)(-0.3827*32768),
	(SINT16)(0.5556*32768)
};
#endif

// ----- bluedroid/encoder/srce/sbc_dct.c -----


#if (SBC_IS_64_MULT_IN_IDCT == FALSE)
#define SBC_COS_PI_SUR_4            (0x00005a82)
#define SBC_COS_PI_SUR_8            (0x00007641)
#define SBC_COS_3PI_SUR_8           (0x000030fb)
#define SBC_COS_PI_SUR_16           (0x00007d8a)
#define SBC_COS_3PI_SUR_16          (0x00006a6d)
#define SBC_COS_5PI_SUR_16          (0x0000471c)
#define SBC_COS_7PI_SUR_16          (0x000018f8)
#define SBC_IDCT_MULT(a,b,c) SBC_MULT_32_16_SIMPLIFIED(a,b,c)
#else
#define SBC_COS_PI_SUR_4            (0x5A827999)
#define SBC_COS_PI_SUR_8            (0x7641AF3C)
#define SBC_COS_3PI_SUR_8           (0x30FBC54D)
#define SBC_COS_PI_SUR_16           (0x7D8A5F3F)
#define SBC_COS_3PI_SUR_16          (0x6A6D98A4)
#define SBC_COS_5PI_SUR_16          (0x471CECE6)
#define SBC_COS_7PI_SUR_16          (0x18F8B83C)
#define SBC_IDCT_MULT(a,b,c) SBC_MULT_32_32(a,b,c)
#endif

#if (SBC_FAST_DCT == FALSE)
extern const SINT16 gas16AnalDCTcoeff8[];
extern const SINT16 gas16AnalDCTcoeff4[];
#endif

void SBC_FastIDCT8(SINT32 *pInVect, SINT32 *pOutVect)
{
#if (SBC_FAST_DCT == TRUE)
#if (SBC_ARM_ASM_OPT==TRUE)
#else
#if (SBC_IPAQ_OPT==TRUE)
#if (SBC_IS_64_MULT_IN_IDCT == TRUE)
    SINT64 s64Temp;
#endif
#else
#if (SBC_IS_64_MULT_IN_IDCT == TRUE)
    SINT32 s32HiTemp;
#else
    SINT32 s32In2Temp;
    SINT32 s32In1Temp;
#endif
#endif
#endif

    SINT32 x0, x1, x2, x3, x4, x5, x6, x7,temp;
    SINT32 res_even[4], res_odd[4];
    SBC_IDCT_MULT(SBC_COS_PI_SUR_4,pInVect[4], x0);

    x1 = (pInVect[3] + pInVect[5])  >>1;
    x2 = (pInVect[2] + pInVect[6])  >>1;
    x3 = (pInVect[1] + pInVect[7])  >>1;
    x4 = (pInVect[0] + pInVect[8])  >>1;
    x5 = (pInVect[9] - pInVect[15]) >>1;
    x6 = (pInVect[10] - pInVect[14])>>1;
    x7 = (pInVect[11] - pInVect[13])>>1;

    temp = x0 ;
    SBC_IDCT_MULT(SBC_COS_PI_SUR_4, ( x0 + x4 ), x0);
    SBC_IDCT_MULT(SBC_COS_PI_SUR_4, ( temp - x4 ), x4);

    x2 -=x6;
    x6 <<= 1 ;

    SBC_IDCT_MULT(SBC_COS_PI_SUR_4,x6, x6);
    temp = x2 ;
    SBC_IDCT_MULT(SBC_COS_PI_SUR_8,( x2 + x6 ), x2);
    SBC_IDCT_MULT(SBC_COS_3PI_SUR_8,( temp - x6 ), x6);

    res_even[ 0 ] = x0 + x2 ;
    res_even[ 1 ] = x4 + x6 ;
    res_even[ 2 ] = x4 - x6 ;
    res_even[ 3 ] = x0 - x2 ;

    x7 <<= 1 ;
    x5 = ( x5 <<1 ) - x7 ;
    x3 = ( x3 <<1 ) - x5 ;
    x1 -= x3 >>1 ;

    SBC_IDCT_MULT(SBC_COS_PI_SUR_4, x5, x5);
    temp = x1 ;
    x1 = x1 + x5 ;
    x5 = temp - x5 ;

    x3 -= x7;
    x7 <<= 1 ;
    SBC_IDCT_MULT(SBC_COS_PI_SUR_4, x7, x7);

    temp = x3 ;
    SBC_IDCT_MULT( SBC_COS_PI_SUR_8,( x3 + x7 ), x3);
    SBC_IDCT_MULT( SBC_COS_3PI_SUR_8,( temp - x7 ), x7);

    SBC_IDCT_MULT((SBC_COS_PI_SUR_16),   ( x1 + x3 ) ,   res_odd[0]);
    SBC_IDCT_MULT((SBC_COS_3PI_SUR_16),  ( x5 + x7 ) ,   res_odd[1]);
    SBC_IDCT_MULT((SBC_COS_5PI_SUR_16),  ( x5 - x7 ) ,   res_odd[2]);
    SBC_IDCT_MULT((SBC_COS_7PI_SUR_16),  ( x1 - x3 ) ,  res_odd[3]);

    pOutVect[0] = (res_even[ 0 ] + res_odd[ 0 ])  ;
    pOutVect[1] = (res_even[ 1 ] + res_odd[ 1 ])  ;
    pOutVect[2] = (res_even[ 2 ] + res_odd[ 2 ])  ;
    pOutVect[3] = (res_even[ 3 ] + res_odd[ 3 ])  ;
    pOutVect[7] = (res_even[ 0 ] - res_odd[ 0 ])  ;
    pOutVect[6] = (res_even[ 1 ] - res_odd[ 1 ])  ;
    pOutVect[5] = (res_even[ 2 ] - res_odd[ 2 ])  ;
    pOutVect[4] = (res_even[ 3 ] - res_odd[ 3 ])  ;
#else
    UINT8 Index, k;
    SINT32 temp;

    for(Index=0; Index<8; Index++)
    {
        temp = 0;
        for(k=0; k<16; k++)
        {

            temp += (gas16AnalDCTcoeff8[(Index*8*2)+k] * (pInVect[k] >> 16));
            temp += ((gas16AnalDCTcoeff8[(Index*8*2)+k] * (pInVect[k] & 0xFFFF)) >> 16);
        }
        pOutVect[Index] = temp;
    }
#endif
}

void SBC_FastIDCT4(SINT32 *pInVect, SINT32 *pOutVect)
{
#if (SBC_FAST_DCT == TRUE)
#if (SBC_ARM_ASM_OPT==TRUE)
#else
#if (SBC_IPAQ_OPT==TRUE)
#if (SBC_IS_64_MULT_IN_IDCT == TRUE)
    SINT64 s64Temp;
#endif
#else
#if (SBC_IS_64_MULT_IN_IDCT == TRUE)
    SINT32 s32HiTemp;
#else
    UINT16 s32In2Temp;
    SINT32 s32In1Temp;
#endif
#endif
#endif
    SINT32 temp,x2;
    SINT32 tmp[8];

    x2=pInVect[2]>>1;
    temp=(pInVect[0]+pInVect[4]);
    SBC_IDCT_MULT((SBC_COS_PI_SUR_4>>1), temp , tmp[0]);
    tmp[1]=x2-tmp[0];
    tmp[0]+=x2;
    temp=(pInVect[1]+pInVect[3]);
    SBC_IDCT_MULT((SBC_COS_3PI_SUR_8>>1), temp , tmp[3]);
    SBC_IDCT_MULT((SBC_COS_PI_SUR_8>>1), temp , tmp[2]);
    temp=(pInVect[5]-pInVect[7]);
    SBC_IDCT_MULT((SBC_COS_3PI_SUR_8>>1), temp , tmp[5]);
    SBC_IDCT_MULT((SBC_COS_PI_SUR_8>>1), temp , tmp[4]);
    tmp[6]=tmp[2]+tmp[5];
    tmp[7]=tmp[3]-tmp[4];
    pOutVect[0] = (tmp[0]+tmp[6]);
    pOutVect[1] = (tmp[1]+tmp[7]);
    pOutVect[2] = (tmp[1]-tmp[7]);
    pOutVect[3] = (tmp[0]-tmp[6]);
#else
    UINT8 Index, k;
    SINT32 temp;

    for(Index=0; Index<4; Index++)
    {
        temp = 0;
        for(k=0; k<8; k++)
        {

            temp += (gas16AnalDCTcoeff4[(Index*4*2)+k] * (pInVect[k] >> 16));
            temp += ((gas16AnalDCTcoeff4[(Index*4*2)+k] * (pInVect[k] & 0xFFFF)) >> 16);
        }
        pOutVect[Index] = temp;
    }
#endif
}

// ----- bluedroid/encoder/srce/sbc_analysis.c -----


#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
#define WIND_4_SUBBANDS_0_1 (SINT32)0x01659F45
#define WIND_4_SUBBANDS_0_2 (SINT32)0x115B1ED2
#define WIND_4_SUBBANDS_1_0 (SINT32)0x001194E6
#define WIND_4_SUBBANDS_1_1 (SINT32)0x029DBAA3
#define WIND_4_SUBBANDS_1_2 (SINT32)0x18F55C90
#define WIND_4_SUBBANDS_1_3 (SINT32)0xF60FAF37
#define WIND_4_SUBBANDS_1_4 (SINT32)0xFF9BB9D5
#define WIND_4_SUBBANDS_2_0 (SINT32)0x0030E2D3
#define WIND_4_SUBBANDS_2_1 (SINT32)0x03B23341
#define WIND_4_SUBBANDS_2_2 (SINT32)0x1F91CA46
#define WIND_4_SUBBANDS_2_3 (SINT32)0xFC4F91D4
#define WIND_4_SUBBANDS_2_4 (SINT32)0x003D239B
#define WIND_4_SUBBANDS_3_0 (SINT32)0x00599403
#define WIND_4_SUBBANDS_3_1 (SINT32)0x041EEE40
#define WIND_4_SUBBANDS_3_2 (SINT32)0x2412F251
#define WIND_4_SUBBANDS_3_3 (SINT32)0x00C8F2BC
#define WIND_4_SUBBANDS_3_4 (SINT32)0x007F88E4
#define WIND_4_SUBBANDS_4_0 (SINT32)0x007DBCC8
#define WIND_4_SUBBANDS_4_1 (SINT32)0x034FEE2C
#define WIND_4_SUBBANDS_4_2 (SINT32)0x25AC1FF2

#define WIND_8_SUBBANDS_0_1 (SINT32)0x00B97348
#define WIND_8_SUBBANDS_0_2 (SINT32)0x08B4307A
#define WIND_8_SUBBANDS_1_0 (SINT32)0x00052173
#define WIND_8_SUBBANDS_1_1 (SINT32)0x01071B96
#define WIND_8_SUBBANDS_1_2 (SINT32)0x0A9F3E9A
#define WIND_8_SUBBANDS_1_3 (SINT32)0xF9312891
#define WIND_8_SUBBANDS_1_4 (SINT32)0xFF8D6793
#define WIND_8_SUBBANDS_2_0 (SINT32)0x000B3F71
#define WIND_8_SUBBANDS_2_1 (SINT32)0x0156B3CA
#define WIND_8_SUBBANDS_2_2 (SINT32)0x0C7D59B6
#define WIND_8_SUBBANDS_2_3 (SINT32)0xFAFF95FC
#define WIND_8_SUBBANDS_2_4 (SINT32)0xFFC9F10E
#define WIND_8_SUBBANDS_3_0 (SINT32)0x00122C7D
#define WIND_8_SUBBANDS_3_1 (SINT32)0x01A1B38B
#define WIND_8_SUBBANDS_3_2 (SINT32)0x0E3BB16F
#define WIND_8_SUBBANDS_3_3 (SINT32)0xFCA86E7E
#define WIND_8_SUBBANDS_3_4 (SINT32)0xFFFA2413
#define WIND_8_SUBBANDS_4_0 (SINT32)0x001AFF89
#define WIND_8_SUBBANDS_4_1 (SINT32)0x01E0224C
#define WIND_8_SUBBANDS_4_2 (SINT32)0x0FC721F9
#define WIND_8_SUBBANDS_4_3 (SINT32)0xFE20435D
#define WIND_8_SUBBANDS_4_4 (SINT32)0x001D8FD2
#define WIND_8_SUBBANDS_5_0 (SINT32)0x00255A62
#define WIND_8_SUBBANDS_5_1 (SINT32)0x0209291F
#define WIND_8_SUBBANDS_5_2 (SINT32)0x110ECEF0
#define WIND_8_SUBBANDS_5_3 (SINT32)0xFF5EEB73
#define WIND_8_SUBBANDS_5_4 (SINT32)0x0034F8B6
#define WIND_8_SUBBANDS_6_0 (SINT32)0x003060F4
#define WIND_8_SUBBANDS_6_1 (SINT32)0x02138653
#define WIND_8_SUBBANDS_6_2 (SINT32)0x120435FA
#define WIND_8_SUBBANDS_6_3 (SINT32)0x005FD0FF
#define WIND_8_SUBBANDS_6_4 (SINT32)0x00415B75
#define WIND_8_SUBBANDS_7_0 (SINT32)0x003A72E7
#define WIND_8_SUBBANDS_7_1 (SINT32)0x01F5F424
#define WIND_8_SUBBANDS_7_2 (SINT32)0x129C226F
#define WIND_8_SUBBANDS_7_3 (SINT32)0x01223EBA
#define WIND_8_SUBBANDS_7_4 (SINT32)0x0044EF48
#define WIND_8_SUBBANDS_8_0 (SINT32)0x0041EC6A
#define WIND_8_SUBBANDS_8_1 (SINT32)0x01A7ECEF
#define WIND_8_SUBBANDS_8_2 (SINT32)0x12CF6C75
#else
#define WIND_4_SUBBANDS_0_1 (SINT16)0x0166
#define WIND_4_SUBBANDS_0_2 (SINT16)0x115B
#define WIND_4_SUBBANDS_1_0 (SINT16)0x0012
#define WIND_4_SUBBANDS_1_1 (SINT16)0x029E
#define WIND_4_SUBBANDS_1_2 (SINT16)0x18F5
#define WIND_4_SUBBANDS_1_3 (SINT16)0xF610
#define WIND_4_SUBBANDS_1_4 (SINT16)0xFF9C
#define WIND_4_SUBBANDS_2_0 (SINT16)0x0031
#define WIND_4_SUBBANDS_2_1 (SINT16)0x03B2
#define WIND_4_SUBBANDS_2_2 (SINT16)0x1F91
#define WIND_4_SUBBANDS_2_3 (SINT16)0xFC50
#define WIND_4_SUBBANDS_2_4 (SINT16)0x003D
#define WIND_4_SUBBANDS_3_0 (SINT16)0x005A
#define WIND_4_SUBBANDS_3_1 (SINT16)0x041F
#define WIND_4_SUBBANDS_3_2 (SINT16)0x2413
#define WIND_4_SUBBANDS_3_3 (SINT16)0x00C9
#define WIND_4_SUBBANDS_3_4 (SINT16)0x0080
#define WIND_4_SUBBANDS_4_0 (SINT16)0x007E
#define WIND_4_SUBBANDS_4_1 (SINT16)0x0350
#define WIND_4_SUBBANDS_4_2 (SINT16)0x25AC

#define WIND_8_SUBBANDS_0_1 (SINT16)0x00B9
#define WIND_8_SUBBANDS_0_2 (SINT16)0x08B4
#define WIND_8_SUBBANDS_1_0 (SINT16)0x0005
#define WIND_8_SUBBANDS_1_1 (SINT16)0x0107
#define WIND_8_SUBBANDS_1_2 (SINT16)0x0A9F
#define WIND_8_SUBBANDS_1_3 (SINT16)0xF931
#define WIND_8_SUBBANDS_1_4 (SINT16)0xFF8D
#define WIND_8_SUBBANDS_2_0 (SINT16)0x000B
#define WIND_8_SUBBANDS_2_1 (SINT16)0x0157
#define WIND_8_SUBBANDS_2_2 (SINT16)0x0C7D
#define WIND_8_SUBBANDS_2_3 (SINT16)0xFB00
#define WIND_8_SUBBANDS_2_4 (SINT16)0xFFCA
#define WIND_8_SUBBANDS_3_0 (SINT16)0x0012
#define WIND_8_SUBBANDS_3_1 (SINT16)0x01A2
#define WIND_8_SUBBANDS_3_2 (SINT16)0x0E3C
#define WIND_8_SUBBANDS_3_3 (SINT16)0xFCA8
#define WIND_8_SUBBANDS_3_4 (SINT16)0xFFFA
#define WIND_8_SUBBANDS_4_0 (SINT16)0x001B
#define WIND_8_SUBBANDS_4_1 (SINT16)0x01E0
#define WIND_8_SUBBANDS_4_2 (SINT16)0x0FC7
#define WIND_8_SUBBANDS_4_3 (SINT16)0xFE20
#define WIND_8_SUBBANDS_4_4 (SINT16)0x001E
#define WIND_8_SUBBANDS_5_0 (SINT16)0x0025
#define WIND_8_SUBBANDS_5_1 (SINT16)0x0209
#define WIND_8_SUBBANDS_5_2 (SINT16)0x110F
#define WIND_8_SUBBANDS_5_3 (SINT16)0xFF5F
#define WIND_8_SUBBANDS_5_4 (SINT16)0x0035
#define WIND_8_SUBBANDS_6_0 (SINT16)0x0030
#define WIND_8_SUBBANDS_6_1 (SINT16)0x0214
#define WIND_8_SUBBANDS_6_2 (SINT16)0x1204
#define WIND_8_SUBBANDS_6_3 (SINT16)0x0060
#define WIND_8_SUBBANDS_6_4 (SINT16)0x0041
#define WIND_8_SUBBANDS_7_0 (SINT16)0x003A
#define WIND_8_SUBBANDS_7_1 (SINT16)0x01F6
#define WIND_8_SUBBANDS_7_2 (SINT16)0x129C
#define WIND_8_SUBBANDS_7_3 (SINT16)0x0122
#define WIND_8_SUBBANDS_7_4 (SINT16)0x0045
#define WIND_8_SUBBANDS_8_0 (SINT16)0x0042
#define WIND_8_SUBBANDS_8_1 (SINT16)0x01A8
#define WIND_8_SUBBANDS_8_2 (SINT16)0x12CF
#endif

#if (SBC_USE_ARM_PRAGMA==TRUE)
#pragma arm section zidata
#endif

#define SHIFTUP_X4                                                               \
{                                                                                   \
    ps32X=(SINT32 *)(pstrEncParams->s16X+pstrEncParams->EncMaxShiftCounter+38);                                 \
    for (i=0;i<9;i++)                                                               \
    {                                                                               \
        *ps32X=*(ps32X-2-(pstrEncParams->ShiftCounter>>1));  ps32X--;                                 \
        *ps32X=*(ps32X-2-(pstrEncParams->ShiftCounter>>1));  ps32X--;                                 \
    }                                                                               \
}
#define SHIFTUP_X4_2                                                              \
{                                                                                   \
    ps32X=(SINT32 *)(pstrEncParams->s16X+pstrEncParams->EncMaxShiftCounter+38);                                   \
    ps32X2=(SINT32 *)(pstrEncParams->s16X+(pstrEncParams->EncMaxShiftCounter<<1)+78);                             \
    for (i=0;i<9;i++)                                                               \
    {                                                                               \
        *ps32X=*(ps32X-2-(pstrEncParams->ShiftCounter>>1));  *(ps32X2)=*(ps32X2-2-(pstrEncParams->ShiftCounter>>1)); ps32X--;  ps32X2--;                     \
        *ps32X=*(ps32X-2-(pstrEncParams->ShiftCounter>>1));  *(ps32X2)=*(ps32X2-2-(pstrEncParams->ShiftCounter>>1)); ps32X--;  ps32X2--;                     \
    }                                                                               \
}

#define SHIFTUP_X8                                                               \
{                                                                                   \
    ps32X=(SINT32 *)(pstrEncParams->s16X+pstrEncParams->EncMaxShiftCounter+78);                                 \
    for (i=0;i<9;i++)                                                               \
    {                                                                               \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  ps32X--;                                 \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  ps32X--;                                 \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  ps32X--;                                 \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  ps32X--;                                 \
    }                                                                               \
}
#define SHIFTUP_X8_2                                                               \
{                                                                                   \
    ps32X=(SINT32 *)(pstrEncParams->s16X+pstrEncParams->EncMaxShiftCounter+78);                                   \
    ps32X2=(SINT32 *)(pstrEncParams->s16X+(pstrEncParams->EncMaxShiftCounter<<1)+158);                             \
    for (i=0;i<9;i++)                                                               \
    {                                                                               \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  *(ps32X2)=*(ps32X2-4-(pstrEncParams->ShiftCounter>>1)); ps32X--;  ps32X2--;                     \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  *(ps32X2)=*(ps32X2-4-(pstrEncParams->ShiftCounter>>1)); ps32X--;  ps32X2--;                     \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  *(ps32X2)=*(ps32X2-4-(pstrEncParams->ShiftCounter>>1)); ps32X--;  ps32X2--;                     \
        *ps32X=*(ps32X-4-(pstrEncParams->ShiftCounter>>1));  *(ps32X2)=*(ps32X2-4-(pstrEncParams->ShiftCounter>>1)); ps32X--;  ps32X2--;                     \
    }                                                                               \
}

#if (SBC_ARM_ASM_OPT==TRUE)
#define WINDOW_ACCU_8_0 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_0_1,(pstrEncParams->s16X[ChOffset+16]-pstrEncParams->s16X[ChOffset+64]);\
        MLA s32Hi,WIND_8_SUBBANDS_0_2,(pstrEncParams->s16X[ChOffset+32]-pstrEncParams->s16X[ChOffset+48]),s32Hi;\
        MOV pstrEncParams->s32DCTY[0],s32Hi;\
    }\
}
#define WINDOW_ACCU_8_1_15 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_1_0,pstrEncParams->s16X[ChOffset+1];\
        MUL s32Hi2,WIND_8_SUBBANDS_1_0,pstrEncParams->s16X[ChOffset+64+15];\
        MLA s32Hi,WIND_8_SUBBANDS_1_1,pstrEncParams->s16X[ChOffset+16+1],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_1_1,pstrEncParams->s16X[ChOffset+48+15],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_1_2,pstrEncParams->s16X[ChOffset+32+1],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_1_2,pstrEncParams->s16X[ChOffset+32+15],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_1_3,pstrEncParams->s16X[ChOffset+48+1],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_1_3,pstrEncParams->s16X[ChOffset+16+15],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_1_4,pstrEncParams->s16X[ChOffset+64+1],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_1_4,pstrEncParams->s16X[ChOffset+15],s32Hi2;\
        MOV pstrEncParams->s32DCTY[1],s32Hi;\
        MOV pstrEncParams->s32DCTY[15],s32Hi2;\
    }\
}
#define WINDOW_ACCU_8_2_14 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_2_0,pstrEncParams->s16X[ChOffset+2];\
        MUL s32Hi2,WIND_8_SUBBANDS_2_0,pstrEncParams->s16X[ChOffset+64+14];\
        MLA s32Hi,WIND_8_SUBBANDS_2_1,pstrEncParams->s16X[ChOffset+16+2],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_2_1,pstrEncParams->s16X[ChOffset+48+14],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_2_2,pstrEncParams->s16X[ChOffset+32+2],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_2_2,pstrEncParams->s16X[ChOffset+32+14],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_2_3,pstrEncParams->s16X[ChOffset+48+2],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_2_3,pstrEncParams->s16X[ChOffset+16+14],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_2_4,pstrEncParams->s16X[ChOffset+64+2],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_2_4,pstrEncParams->s16X[ChOffset+14],s32Hi2;\
        MOV pstrEncParams->s32DCTY[2],s32Hi;\
        MOV pstrEncParams->s32DCTY[14],s32Hi2;\
    }\
}
#define WINDOW_ACCU_8_3_13 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_3_0,pstrEncParams->s16X[ChOffset+3];\
        MUL s32Hi2,WIND_8_SUBBANDS_3_0,pstrEncParams->s16X[ChOffset+64+13];\
        MLA s32Hi,WIND_8_SUBBANDS_3_1,pstrEncParams->s16X[ChOffset+16+3],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_3_1,pstrEncParams->s16X[ChOffset+48+13],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_3_2,pstrEncParams->s16X[ChOffset+32+3],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_3_2,pstrEncParams->s16X[ChOffset+32+13],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_3_3,pstrEncParams->s16X[ChOffset+48+3],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_3_3,pstrEncParams->s16X[ChOffset+16+13],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_3_4,pstrEncParams->s16X[ChOffset+64+3],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_3_4,pstrEncParams->s16X[ChOffset+13],s32Hi2;\
        MOV pstrEncParams->s32DCTY[3],s32Hi;\
        MOV pstrEncParams->s32DCTY[13],s32Hi2;\
    }\
}
#define WINDOW_ACCU_8_4_12 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_4_0,pstrEncParams->s16X[ChOffset+4];\
        MUL s32Hi2,WIND_8_SUBBANDS_4_0,pstrEncParams->s16X[ChOffset+64+12];\
        MLA s32Hi,WIND_8_SUBBANDS_4_1,pstrEncParams->s16X[ChOffset+16+4],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_4_1,pstrEncParams->s16X[ChOffset+48+12],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_4_2,pstrEncParams->s16X[ChOffset+32+4],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_4_2,pstrEncParams->s16X[ChOffset+32+12],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_4_3,pstrEncParams->s16X[ChOffset+48+4],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_4_3,pstrEncParams->s16X[ChOffset+16+12],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_4_4,pstrEncParams->s16X[ChOffset+64+4],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_4_4,pstrEncParams->s16X[ChOffset+12],s32Hi2;\
        MOV pstrEncParams->s32DCTY[4],s32Hi;\
        MOV pstrEncParams->s32DCTY[12],s32Hi2;\
    }\
}
#define WINDOW_ACCU_8_5_11 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_5_0,pstrEncParams->s16X[ChOffset+5];\
        MUL s32Hi2,WIND_8_SUBBANDS_5_0,pstrEncParams->s16X[ChOffset+64+11];\
        MLA s32Hi,WIND_8_SUBBANDS_5_1,pstrEncParams->s16X[ChOffset+16+5],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_5_1,pstrEncParams->s16X[ChOffset+48+11],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_5_2,pstrEncParams->s16X[ChOffset+32+5],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_5_2,pstrEncParams->s16X[ChOffset+32+11],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_5_3,pstrEncParams->s16X[ChOffset+48+5],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_5_3,pstrEncParams->s16X[ChOffset+16+11],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_5_4,pstrEncParams->s16X[ChOffset+64+5],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_5_4,pstrEncParams->s16X[ChOffset+11],s32Hi2;\
        MOV pstrEncParams->s32DCTY[5],s32Hi;\
        MOV pstrEncParams->s32DCTY[11],s32Hi2;\
    }\
}
#define WINDOW_ACCU_8_6_10 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_6_0,pstrEncParams->s16X[ChOffset+6];\
        MUL s32Hi2,WIND_8_SUBBANDS_6_0,pstrEncParams->s16X[ChOffset+64+10];\
        MLA s32Hi,WIND_8_SUBBANDS_6_1,pstrEncParams->s16X[ChOffset+16+6],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_6_1,pstrEncParams->s16X[ChOffset+48+10],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_6_2,pstrEncParams->s16X[ChOffset+32+6],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_6_2,pstrEncParams->s16X[ChOffset+32+10],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_6_3,pstrEncParams->s16X[ChOffset+48+6],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_6_3,pstrEncParams->s16X[ChOffset+16+10],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_6_4,pstrEncParams->s16X[ChOffset+64+6],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_6_4,pstrEncParams->s16X[ChOffset+10],s32Hi2;\
        MOV pstrEncParams->s32DCTY[6],s32Hi;\
        MOV pstrEncParams->s32DCTY[10],s32Hi2;\
    }\
}
#define WINDOW_ACCU_8_7_9 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_7_0,pstrEncParams->s16X[ChOffset+7];\
        MUL s32Hi2,WIND_8_SUBBANDS_7_0,pstrEncParams->s16X[ChOffset+64+9];\
        MLA s32Hi,WIND_8_SUBBANDS_7_1,pstrEncParams->s16X[ChOffset+16+7],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_7_1,pstrEncParams->s16X[ChOffset+48+9],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_7_2,pstrEncParams->s16X[ChOffset+32+7],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_7_2,pstrEncParams->s16X[ChOffset+32+9],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_7_3,pstrEncParams->s16X[ChOffset+48+7],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_7_3,pstrEncParams->s16X[ChOffset+16+9],s32Hi2;\
        MLA s32Hi,WIND_8_SUBBANDS_7_4,pstrEncParams->s16X[ChOffset+64+7],s32Hi;\
        MLA s32Hi2,WIND_8_SUBBANDS_7_4,pstrEncParams->s16X[ChOffset+9],s32Hi2;\
        MOV pstrEncParams->s32DCTY[7],s32Hi;\
        MOV pstrEncParams->s32DCTY[9],s32Hi2;\
    }\
}
#define WINDOW_ACCU_8_8 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_8_SUBBANDS_8_0,(pstrEncParams->s16X[ChOffset+8]+pstrEncParams->s16X[ChOffset+8+64]);\
        MLA s32Hi,WIND_8_SUBBANDS_8_1,(pstrEncParams->s16X[ChOffset+8+16]+pstrEncParams->s16X[ChOffset+8+64]),s32Hi;\
        MLA s32Hi,WIND_8_SUBBANDS_8_2,pstrEncParams->s16X[ChOffset+8+32],s32Hi;\
        MOV pstrEncParams->s32DCTY[8],s32Hi;\
    }\
}
#define WINDOW_ACCU_4_0 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_4_SUBBANDS_0_1,(pstrEncParams->s16X[ChOffset+8]-pstrEncParams->s16X[ChOffset+32]);\
        MLA s32Hi,WIND_4_SUBBANDS_0_2,(pstrEncParams->s16X[ChOffset+16]-pstrEncParams->s16X[ChOffset+24]),s32Hi;\
        MOV pstrEncParams->s32DCTY[0],s32Hi;\
    }\
}
#define WINDOW_ACCU_4_1_7 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_4_SUBBANDS_1_0,pstrEncParams->s16X[ChOffset+1];\
        MUL s32Hi2,WIND_4_SUBBANDS_1_0,pstrEncParams->s16X[ChOffset+32+7];\
        MLA s32Hi,WIND_4_SUBBANDS_1_1,pstrEncParams->s16X[ChOffset+8+1],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_1_1,pstrEncParams->s16X[ChOffset+24+7],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_1_2,pstrEncParams->s16X[ChOffset+16+1],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_1_2,pstrEncParams->s16X[ChOffset+16+7],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_1_3,pstrEncParams->s16X[ChOffset+24+1],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_1_3,pstrEncParams->s16X[ChOffset+8+7],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_1_4,pstrEncParams->s16X[ChOffset+32+1],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_1_4,pstrEncParams->s16X[ChOffset+7],s32Hi2;\
        MOV pstrEncParams->s32DCTY[1],s32Hi;\
        MOV pstrEncParams->s32DCTY[7],s32Hi2;\
    }\
}
#define WINDOW_ACCU_4_2_6 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_4_SUBBANDS_2_0,pstrEncParams->s16X[ChOffset+2];\
        MUL s32Hi2,WIND_4_SUBBANDS_2_0,pstrEncParams->s16X[ChOffset+32+6];\
        MLA s32Hi,WIND_4_SUBBANDS_2_1,pstrEncParams->s16X[ChOffset+8+2],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_2_1,pstrEncParams->s16X[ChOffset+24+6],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_2_2,pstrEncParams->s16X[ChOffset+16+2],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_2_2,pstrEncParams->s16X[ChOffset+16+6],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_2_3,pstrEncParams->s16X[ChOffset+24+2],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_2_3,pstrEncParams->s16X[ChOffset+8+6],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_2_4,pstrEncParams->s16X[ChOffset+32+2],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_2_4,pstrEncParams->s16X[ChOffset+6],s32Hi2;\
        MOV pstrEncParams->s32DCTY[2],s32Hi;\
        MOV pstrEncParams->s32DCTY[6],s32Hi2;\
    }\
}
#define WINDOW_ACCU_4_3_5 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_4_SUBBANDS_3_0,pstrEncParams->s16X[ChOffset+3];\
        MUL s32Hi2,WIND_4_SUBBANDS_3_0,pstrEncParams->s16X[ChOffset+32+5];\
        MLA s32Hi,WIND_4_SUBBANDS_3_1,pstrEncParams->s16X[ChOffset+8+3],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_3_1,pstrEncParams->s16X[ChOffset+24+5],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_3_2,pstrEncParams->s16X[ChOffset+16+3],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_3_2,pstrEncParams->s16X[ChOffset+16+5],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_3_3,pstrEncParams->s16X[ChOffset+24+3],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_3_3,pstrEncParams->s16X[ChOffset+8+5],s32Hi2;\
        MLA s32Hi,WIND_4_SUBBANDS_3_4,pstrEncParams->s16X[ChOffset+32+3],s32Hi;\
        MLA s32Hi2,WIND_4_SUBBANDS_3_4,pstrEncParams->s16X[ChOffset+5],s32Hi2;\
        MOV pstrEncParams->s32DCTY[3],s32Hi;\
        MOV pstrEncParams->s32DCTY[5],s32Hi2;\
    }\
}
#define WINDOW_ACCU_4_4 \
{\
    __asm\
    {\
        MUL s32Hi,WIND_4_SUBBANDS_4_0,(pstrEncParams->s16X[ChOffset+4]+pstrEncParams->s16X[ChOffset+4+32]);\
        MLA s32Hi,WIND_4_SUBBANDS_4_1,(pstrEncParams->s16X[ChOffset+4+8]+pstrEncParams->s16X[ChOffset+4+24]),s32Hi;\
        MLA s32Hi,WIND_4_SUBBANDS_4_2,pstrEncParams->s16X[ChOffset+4+16],s32Hi;\
        MOV pstrEncParams->s32DCTY[4],s32Hi;\
    }\
}

#define WINDOW_PARTIAL_4 \
{\
    WINDOW_ACCU_4_0;     WINDOW_ACCU_4_1_7;\
    WINDOW_ACCU_4_2_6;   WINDOW_ACCU_4_3_5;\
    WINDOW_ACCU_4_4;\
}

#define WINDOW_PARTIAL_8 \
{\
    WINDOW_ACCU_8_0;     WINDOW_ACCU_8_1_15;\
    WINDOW_ACCU_8_2_14;  WINDOW_ACCU_8_3_13;\
    WINDOW_ACCU_8_4_12;  WINDOW_ACCU_8_5_11;\
    WINDOW_ACCU_8_6_10;  WINDOW_ACCU_8_7_9;\
    WINDOW_ACCU_8_8;\
}

#else
#if (SBC_IPAQ_OPT==TRUE)

#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
#define WINDOW_ACCU_8_0 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_0_1*(SINT64)(pstrEncParams->s16X[ChOffset+16]-pstrEncParams->s16X[ChOffset+64]);\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_0_2*(SINT64)(pstrEncParams->s16X[ChOffset+32]-pstrEncParams->s16X[ChOffset+48]);\
    pstrEncParams->s32DCTY[0]=(SINT32)(s64Temp>>16);\
}
#define WINDOW_ACCU_8_1_15 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_1_0*(SINT64)pstrEncParams->s16X[ChOffset+1];\
    s64Temp2=(SINT64)WIND_8_SUBBANDS_1_0*(SINT64)pstrEncParams->s16X[ChOffset+64+15];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_1_1*(SINT64)pstrEncParams->s16X[ChOffset+16+1];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_1_1*(SINT64)pstrEncParams->s16X[ChOffset+48+15];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_1_2*(SINT64)pstrEncParams->s16X[ChOffset+32+1];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_1_2*(SINT64)pstrEncParams->s16X[ChOffset+32+15];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_1_3*(SINT64)pstrEncParams->s16X[ChOffset+48+1];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_1_3*(SINT64)pstrEncParams->s16X[ChOffset+16+15];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_1_4*(SINT64)pstrEncParams->s16X[ChOffset+64+1];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_1_4*(SINT64)pstrEncParams->s16X[ChOffset+15];\
    pstrEncParams->s32DCTY[1]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[15]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_8_2_14 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_2_0*(SINT64)pstrEncParams->s16X[ChOffset+2];\
    s64Temp2=(SINT64)WIND_8_SUBBANDS_2_0*(SINT64)pstrEncParams->s16X[ChOffset+64+14];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_2_1*(SINT64)pstrEncParams->s16X[ChOffset+16+2];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_2_1*(SINT64)pstrEncParams->s16X[ChOffset+48+14];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_2_2*(SINT64)pstrEncParams->s16X[ChOffset+32+2];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_2_2*(SINT64)pstrEncParams->s16X[ChOffset+32+14];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_2_3*(SINT64)pstrEncParams->s16X[ChOffset+48+2];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_2_3*(SINT64)pstrEncParams->s16X[ChOffset+16+14];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_2_4*(SINT64)pstrEncParams->s16X[ChOffset+64+2];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_2_4*(SINT64)pstrEncParams->s16X[ChOffset+14];\
    pstrEncParams->s32DCTY[2]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[14]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_8_3_13 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_3_0*(SINT64)pstrEncParams->s16X[ChOffset+3];\
    s64Temp2=(SINT64)WIND_8_SUBBANDS_3_0*(SINT64)pstrEncParams->s16X[ChOffset+64+13];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_3_1*(SINT64)pstrEncParams->s16X[ChOffset+16+3];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_3_1*(SINT64)pstrEncParams->s16X[ChOffset+48+13];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_3_2*(SINT64)pstrEncParams->s16X[ChOffset+32+3];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_3_2*(SINT64)pstrEncParams->s16X[ChOffset+32+13];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_3_3*(SINT64)pstrEncParams->s16X[ChOffset+48+3];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_3_3*(SINT64)pstrEncParams->s16X[ChOffset+16+13];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_3_4*(SINT64)pstrEncParams->s16X[ChOffset+64+3];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_3_4*(SINT64)pstrEncParams->s16X[ChOffset+13];\
    pstrEncParams->s32DCTY[3]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[13]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_8_4_12 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_4_0*(SINT64)pstrEncParams->s16X[ChOffset+4];\
    s64Temp2=(SINT64)WIND_8_SUBBANDS_4_0*(SINT64)pstrEncParams->s16X[ChOffset+64+12];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_4_1*(SINT64)pstrEncParams->s16X[ChOffset+16+4];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_4_1*(SINT64)pstrEncParams->s16X[ChOffset+48+12];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_4_2*(SINT64)pstrEncParams->s16X[ChOffset+32+4];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_4_2*(SINT64)pstrEncParams->s16X[ChOffset+32+12];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_4_3*(SINT64)pstrEncParams->s16X[ChOffset+48+4];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_4_3*(SINT64)pstrEncParams->s16X[ChOffset+16+12];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_4_4*(SINT64)pstrEncParams->s16X[ChOffset+64+4];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_4_4*(SINT64)pstrEncParams->s16X[ChOffset+12];\
    pstrEncParams->s32DCTY[4]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[12]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_8_5_11 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_5_0*(SINT64)pstrEncParams->s16X[ChOffset+5];\
    s64Temp2=(SINT64)WIND_8_SUBBANDS_5_0*(SINT64)pstrEncParams->s16X[ChOffset+64+11];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_5_1*(SINT64)pstrEncParams->s16X[ChOffset+16+5];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_5_1*(SINT64)pstrEncParams->s16X[ChOffset+48+11];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_5_2*(SINT64)pstrEncParams->s16X[ChOffset+32+5];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_5_2*(SINT64)pstrEncParams->s16X[ChOffset+32+11];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_5_3*(SINT64)pstrEncParams->s16X[ChOffset+48+5];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_5_3*(SINT64)pstrEncParams->s16X[ChOffset+16+11];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_5_4*(SINT64)pstrEncParams->s16X[ChOffset+64+5];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_5_4*(SINT64)pstrEncParams->s16X[ChOffset+11];\
    pstrEncParams->s32DCTY[5]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[11]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_8_6_10 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_6_0*(SINT64)pstrEncParams->s16X[ChOffset+6];\
    s64Temp2=(SINT64)WIND_8_SUBBANDS_6_0*(SINT64)pstrEncParams->s16X[ChOffset+64+10];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_6_1*(SINT64)pstrEncParams->s16X[ChOffset+16+6];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_6_1*(SINT64)pstrEncParams->s16X[ChOffset+48+10];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_6_2*(SINT64)pstrEncParams->s16X[ChOffset+32+6];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_6_2*(SINT64)pstrEncParams->s16X[ChOffset+32+10];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_6_3*(SINT64)pstrEncParams->s16X[ChOffset+48+6];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_6_3*(SINT64)pstrEncParams->s16X[ChOffset+16+10];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_6_4*(SINT64)pstrEncParams->s16X[ChOffset+64+6];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_6_4*(SINT64)pstrEncParams->s16X[ChOffset+10];\
    pstrEncParams->s32DCTY[6]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[10]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_8_7_9 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_7_0*(SINT64)pstrEncParams->s16X[ChOffset+7];\
    s64Temp2=(SINT64)WIND_8_SUBBANDS_7_0*(SINT64)pstrEncParams->s16X[ChOffset+64+9];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_7_1*(SINT64)pstrEncParams->s16X[ChOffset+16+7];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_7_1*(SINT64)pstrEncParams->s16X[ChOffset+48+9];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_7_2*(SINT64)pstrEncParams->s16X[ChOffset+32+7];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_7_2*(SINT64)pstrEncParams->s16X[ChOffset+32+9];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_7_3*(SINT64)pstrEncParams->s16X[ChOffset+48+7];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_7_3*(SINT64)pstrEncParams->s16X[ChOffset+16+9];\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_7_4*(SINT64)pstrEncParams->s16X[ChOffset+64+7];\
    s64Temp2+=(SINT64)WIND_8_SUBBANDS_7_4*(SINT64)pstrEncParams->s16X[ChOffset+9];\
    pstrEncParams->s32DCTY[7]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[9]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_8_8 \
{\
    s64Temp=(SINT64)WIND_8_SUBBANDS_8_0*(SINT64)(pstrEncParams->s16X[ChOffset+8]+pstrEncParams->s16X[ChOffset+64+8]);\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_8_1*(SINT64)(pstrEncParams->s16X[ChOffset+16+8]+pstrEncParams->s16X[ChOffset+48+8]);\
    s64Temp+=(SINT64)WIND_8_SUBBANDS_8_2*(SINT64)pstrEncParams->s16X[ChOffset+32+8];\
    pstrEncParams->s32DCTY[8]=(SINT32)(s64Temp>>16);\
}
#define WINDOW_ACCU_4_0 \
{\
    s64Temp=(SINT64)WIND_4_SUBBANDS_0_1*(SINT64)(pstrEncParams->s16X[ChOffset+8]-pstrEncParams->s16X[ChOffset+32]);\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_0_2*(SINT64)(pstrEncParams->s16X[ChOffset+16]-pstrEncParams->s16X[ChOffset+24]);\
    pstrEncParams->s32DCTY[0]=(SINT32)(s64Temp>>16);\
}
#define WINDOW_ACCU_4_1_7 \
{\
    s64Temp=(SINT64)WIND_4_SUBBANDS_1_0*(SINT64)pstrEncParams->s16X[ChOffset+1];\
    s64Temp2=(SINT64)WIND_4_SUBBANDS_1_0*(SINT64)pstrEncParams->s16X[ChOffset+32+7];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_1_1*(SINT64)pstrEncParams->s16X[ChOffset+8+1];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_1_1*(SINT64)pstrEncParams->s16X[ChOffset+24+7];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_1_2*(SINT64)pstrEncParams->s16X[ChOffset+16+1];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_1_2*(SINT64)pstrEncParams->s16X[ChOffset+16+7];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_1_3*(SINT64)pstrEncParams->s16X[ChOffset+24+1];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_1_3*(SINT64)pstrEncParams->s16X[ChOffset+8+7];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_1_4*(SINT64)pstrEncParams->s16X[ChOffset+32+1];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_1_4*(SINT64)pstrEncParams->s16X[ChOffset+7];\
    pstrEncParams->s32DCTY[1]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[7]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_4_2_6 \
{\
    s64Temp=(SINT64)WIND_4_SUBBANDS_2_0*(SINT64)pstrEncParams->s16X[ChOffset+2];\
    s64Temp2=(SINT64)WIND_4_SUBBANDS_2_0*(SINT64)pstrEncParams->s16X[ChOffset+32+6];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_2_1*(SINT64)pstrEncParams->s16X[ChOffset+8+2];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_2_1*(SINT64)pstrEncParams->s16X[ChOffset+24+6];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_2_2*(SINT64)pstrEncParams->s16X[ChOffset+16+2];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_2_2*(SINT64)pstrEncParams->s16X[ChOffset+16+6];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_2_3*(SINT64)pstrEncParams->s16X[ChOffset+24+2];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_2_3*(SINT64)pstrEncParams->s16X[ChOffset+8+6];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_2_4*(SINT64)pstrEncParams->s16X[ChOffset+32+2];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_2_4*(SINT64)pstrEncParams->s16X[ChOffset+6];\
    pstrEncParams->s32DCTY[2]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[6]=(SINT32)(s64Temp2>>16);\
}
#define WINDOW_ACCU_4_3_5 \
{\
    s64Temp=(SINT64)WIND_4_SUBBANDS_3_0*(SINT64)pstrEncParams->s16X[ChOffset+3];\
    s64Temp2=(SINT64)WIND_4_SUBBANDS_3_0*(SINT64)pstrEncParams->s16X[ChOffset+32+5];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_3_1*(SINT64)pstrEncParams->s16X[ChOffset+8+3];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_3_1*(SINT64)pstrEncParams->s16X[ChOffset+24+5];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_3_2*(SINT64)pstrEncParams->s16X[ChOffset+16+3];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_3_2*(SINT64)pstrEncParams->s16X[ChOffset+16+5];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_3_3*(SINT64)pstrEncParams->s16X[ChOffset+24+3];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_3_3*(SINT64)pstrEncParams->s16X[ChOffset+8+5];\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_3_4*(SINT64)pstrEncParams->s16X[ChOffset+32+3];\
    s64Temp2+=(SINT64)WIND_4_SUBBANDS_3_4*(SINT64)pstrEncParams->s16X[ChOffset+5];\
    pstrEncParams->s32DCTY[3]=(SINT32)(s64Temp>>16);\
    pstrEncParams->s32DCTY[5]=(SINT32)(s64Temp2>>16);\
}

#define WINDOW_ACCU_4_4 \
{\
    s64Temp=(SINT64)WIND_4_SUBBANDS_4_0*(SINT64)(pstrEncParams->s16X[ChOffset+4]+pstrEncParams->s16X[ChOffset+4+32]);\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_4_1*(SINT64)(pstrEncParams->s16X[ChOffset+4+8]+pstrEncParams->s16X[ChOffset+4+24]);\
    s64Temp+=(SINT64)WIND_4_SUBBANDS_4_2*(SINT64)pstrEncParams->s16X[ChOffset+4+16];\
    pstrEncParams->s32DCTY[4]=(SINT32)(s64Temp>>16);\
}
#else
#define WINDOW_ACCU_8_0 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_0_1*(SINT32)(pstrEncParams->s16X[ChOffset+16]-pstrEncParams->s16X[ChOffset+64]);\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_0_2*(SINT32)(pstrEncParams->s16X[ChOffset+32]-pstrEncParams->s16X[ChOffset+48]);\
    pstrEncParams->s32DCTY[0]=(SINT32)s32Temp;\
}
#define WINDOW_ACCU_8_1_15 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_1_0*(SINT32)pstrEncParams->s16X[ChOffset+1];\
    s32Temp2=(SINT32)WIND_8_SUBBANDS_1_0*(SINT32)pstrEncParams->s16X[ChOffset+64+15];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_1_1*(SINT32)pstrEncParams->s16X[ChOffset+16+1];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_1_1*(SINT32)pstrEncParams->s16X[ChOffset+48+15];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_1_2*(SINT32)pstrEncParams->s16X[ChOffset+32+1];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_1_2*(SINT32)pstrEncParams->s16X[ChOffset+32+15];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_1_3*(SINT32)pstrEncParams->s16X[ChOffset+48+1];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_1_3*(SINT32)pstrEncParams->s16X[ChOffset+16+15];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_1_4*(SINT32)pstrEncParams->s16X[ChOffset+64+1];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_1_4*(SINT32)pstrEncParams->s16X[ChOffset+15];\
    pstrEncParams->s32DCTY[1]=(SINT32)s32Temp;\
    pstrEncParams->s32DCTY[15]=(SINT32)s32Temp2;\
}
#define WINDOW_ACCU_8_2_14 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_2_0*(SINT32)pstrEncParams->s16X[ChOffset+2];\
    s32Temp2=(SINT32)WIND_8_SUBBANDS_2_0*(SINT32)pstrEncParams->s16X[ChOffset+64+14];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_2_1*(SINT32)pstrEncParams->s16X[ChOffset+16+2];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_2_1*(SINT32)pstrEncParams->s16X[ChOffset+48+14];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_2_2*(SINT32)pstrEncParams->s16X[ChOffset+32+2];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_2_2*(SINT32)pstrEncParams->s16X[ChOffset+32+14];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_2_3*(SINT32)pstrEncParams->s16X[ChOffset+48+2];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_2_3*(SINT32)pstrEncParams->s16X[ChOffset+16+14];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_2_4*(SINT32)pstrEncParams->s16X[ChOffset+64+2];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_2_4*(SINT32)pstrEncParams->s16X[ChOffset+14];\
    pstrEncParams->s32DCTY[2]=(SINT32)s32Temp;\
    pstrEncParams->s32DCTY[14]=(SINT32)s32Temp2;\
}
#define WINDOW_ACCU_8_3_13 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_3_0*(SINT32)pstrEncParams->s16X[ChOffset+3];\
    s32Temp2=(SINT32)WIND_8_SUBBANDS_3_0*(SINT32)pstrEncParams->s16X[ChOffset+64+13];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_3_1*(SINT32)pstrEncParams->s16X[ChOffset+16+3];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_3_1*(SINT32)pstrEncParams->s16X[ChOffset+48+13];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_3_2*(SINT32)pstrEncParams->s16X[ChOffset+32+3];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_3_2*(SINT32)pstrEncParams->s16X[ChOffset+32+13];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_3_3*(SINT32)pstrEncParams->s16X[ChOffset+48+3];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_3_3*(SINT32)pstrEncParams->s16X[ChOffset+16+13];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_3_4*(SINT32)pstrEncParams->s16X[ChOffset+64+3];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_3_4*(SINT32)pstrEncParams->s16X[ChOffset+13];\
    pstrEncParams->s32DCTY[3]=(SINT32)s32Temp;\
    pstrEncParams->s32DCTY[13]=(SINT32)s32Temp2;\
}
#define WINDOW_ACCU_8_4_12 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_4_0*(SINT32)pstrEncParams->s16X[ChOffset+4];\
    s32Temp2=(SINT32)WIND_8_SUBBANDS_4_0*(SINT32)pstrEncParams->s16X[ChOffset+64+12];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_4_1*(SINT32)pstrEncParams->s16X[ChOffset+16+4];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_4_1*(SINT32)pstrEncParams->s16X[ChOffset+48+12];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_4_2*(SINT32)pstrEncParams->s16X[ChOffset+32+4];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_4_2*(SINT32)pstrEncParams->s16X[ChOffset+32+12];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_4_3*(SINT32)pstrEncParams->s16X[ChOffset+48+4];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_4_3*(SINT32)pstrEncParams->s16X[ChOffset+16+12];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_4_4*(SINT32)pstrEncParams->s16X[ChOffset+64+4];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_4_4*(SINT32)pstrEncParams->s16X[ChOffset+12];\
    pstrEncParams->s32DCTY[4]=(SINT32)s32Temp;\
    pstrEncParams->s32DCTY[12]=(SINT32)s32Temp2;\
}
#define WINDOW_ACCU_8_5_11 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_5_0*(SINT32)pstrEncParams->s16X[ChOffset+5];\
    s32Temp2=(SINT32)WIND_8_SUBBANDS_5_0*(SINT32)pstrEncParams->s16X[ChOffset+64+11];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_5_1*(SINT32)pstrEncParams->s16X[ChOffset+16+5];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_5_1*(SINT32)pstrEncParams->s16X[ChOffset+48+11];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_5_2*(SINT32)pstrEncParams->s16X[ChOffset+32+5];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_5_2*(SINT32)pstrEncParams->s16X[ChOffset+32+11];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_5_3*(SINT32)pstrEncParams->s16X[ChOffset+48+5];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_5_3*(SINT32)pstrEncParams->s16X[ChOffset+16+11];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_5_4*(SINT32)pstrEncParams->s16X[ChOffset+64+5];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_5_4*(SINT32)pstrEncParams->s16X[ChOffset+11];\
    pstrEncParams->s32DCTY[5]=(SINT32)s32Temp;\
    pstrEncParams->s32DCTY[11]=(SINT32)s32Temp2;\
}
#define WINDOW_ACCU_8_6_10 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_6_0*(SINT32)pstrEncParams->s16X[ChOffset+6];\
    s32Temp2=(SINT32)WIND_8_SUBBANDS_6_0*(SINT32)pstrEncParams->s16X[ChOffset+64+10];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_6_1*(SINT32)pstrEncParams->s16X[ChOffset+16+6];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_6_1*(SINT32)pstrEncParams->s16X[ChOffset+48+10];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_6_2*(SINT32)pstrEncParams->s16X[ChOffset+32+6];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_6_2*(SINT32)pstrEncParams->s16X[ChOffset+32+10];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_6_3*(SINT32)pstrEncParams->s16X[ChOffset+48+6];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_6_3*(SINT32)pstrEncParams->s16X[ChOffset+16+10];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_6_4*(SINT32)pstrEncParams->s16X[ChOffset+64+6];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_6_4*(SINT32)pstrEncParams->s16X[ChOffset+10];\
    pstrEncParams->s32DCTY[6]=(SINT32)s32Temp;\
    pstrEncParams->s32DCTY[10]=(SINT32)s32Temp2;\
}
#define WINDOW_ACCU_8_7_9 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_7_0*(SINT32)pstrEncParams->s16X[ChOffset+7];\
    s32Temp2=(SINT32)WIND_8_SUBBANDS_7_0*(SINT32)pstrEncParams->s16X[ChOffset+64+9];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_7_1*(SINT32)pstrEncParams->s16X[ChOffset+16+7];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_7_1*(SINT32)pstrEncParams->s16X[ChOffset+48+9];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_7_2*(SINT32)pstrEncParams->s16X[ChOffset+32+7];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_7_2*(SINT32)pstrEncParams->s16X[ChOffset+32+9];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_7_3*(SINT32)pstrEncParams->s16X[ChOffset+48+7];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_7_3*(SINT32)pstrEncParams->s16X[ChOffset+16+9];\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_7_4*(SINT32)pstrEncParams->s16X[ChOffset+64+7];\
    s32Temp2+=(SINT32)WIND_8_SUBBANDS_7_4*(SINT32)pstrEncParams->s16X[ChOffset+9];\
    pstrEncParams->s32DCTY[7]=(SINT32)s32Temp;\
    pstrEncParams->s32DCTY[9]=(SINT32)s32Temp2;\
}
#define WINDOW_ACCU_8_8 \
{\
    s32Temp=(SINT32)WIND_8_SUBBANDS_8_0*(SINT32)(pstrEncParams->s16X[ChOffset+8]+pstrEncParams->s16X[ChOffset+64+8]);\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_8_1*(SINT32)(pstrEncParams->s16X[ChOffset+16+8]+pstrEncParams->s16X[ChOffset+48+8]);\
    s32Temp+=(SINT32)WIND_8_SUBBANDS_8_2*(SINT32)pstrEncParams->s16X[ChOffset+32+8];\
    pstrEncParams->s32DCTY[8]=(SINT32)s32Temp;\
}
#define WINDOW_ACCU_4_0 \
{\
    s32Temp=(SINT32)WIND_4_SUBBANDS_0_1*(SINT32)(pstrEncParams->s16X[ChOffset+8]-pstrEncParams->s16X[ChOffset+32]);\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_0_2*(SINT32)(pstrEncParams->s16X[ChOffset+16]-pstrEncParams->s16X[ChOffset+24]);\
    pstrEncParams->s32DCTY[0]=(SINT32)(s32Temp);\
}
#define WINDOW_ACCU_4_1_7 \
{\
    s32Temp=(SINT32)WIND_4_SUBBANDS_1_0*(SINT32)pstrEncParams->s16X[ChOffset+1];\
    s32Temp2=(SINT32)WIND_4_SUBBANDS_1_0*(SINT32)pstrEncParams->s16X[ChOffset+32+7];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_1_1*(SINT32)pstrEncParams->s16X[ChOffset+8+1];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_1_1*(SINT32)pstrEncParams->s16X[ChOffset+24+7];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_1_2*(SINT32)pstrEncParams->s16X[ChOffset+16+1];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_1_2*(SINT32)pstrEncParams->s16X[ChOffset+16+7];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_1_3*(SINT32)pstrEncParams->s16X[ChOffset+24+1];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_1_3*(SINT32)pstrEncParams->s16X[ChOffset+8+7];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_1_4*(SINT32)pstrEncParams->s16X[ChOffset+32+1];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_1_4*(SINT32)pstrEncParams->s16X[ChOffset+7];\
    pstrEncParams->s32DCTY[1]=(SINT32)(s32Temp);\
    pstrEncParams->s32DCTY[7]=(SINT32)(s32Temp2);\
}
#define WINDOW_ACCU_4_2_6 \
{\
    s32Temp=(SINT32)WIND_4_SUBBANDS_2_0*(SINT32)pstrEncParams->s16X[ChOffset+2];\
    s32Temp2=(SINT32)WIND_4_SUBBANDS_2_0*(SINT32)pstrEncParams->s16X[ChOffset+32+6];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_2_1*(SINT32)pstrEncParams->s16X[ChOffset+8+2];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_2_1*(SINT32)pstrEncParams->s16X[ChOffset+24+6];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_2_2*(SINT32)pstrEncParams->s16X[ChOffset+16+2];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_2_2*(SINT32)pstrEncParams->s16X[ChOffset+16+6];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_2_3*(SINT32)pstrEncParams->s16X[ChOffset+24+2];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_2_3*(SINT32)pstrEncParams->s16X[ChOffset+8+6];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_2_4*(SINT32)pstrEncParams->s16X[ChOffset+32+2];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_2_4*(SINT32)pstrEncParams->s16X[ChOffset+6];\
    pstrEncParams->s32DCTY[2]=(SINT32)(s32Temp);\
    pstrEncParams->s32DCTY[6]=(SINT32)(s32Temp2);\
}
#define WINDOW_ACCU_4_3_5 \
{\
    s32Temp=(SINT32)WIND_4_SUBBANDS_3_0*(SINT32)pstrEncParams->s16X[ChOffset+3];\
    s32Temp2=(SINT32)WIND_4_SUBBANDS_3_0*(SINT32)pstrEncParams->s16X[ChOffset+32+5];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_3_1*(SINT32)pstrEncParams->s16X[ChOffset+8+3];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_3_1*(SINT32)pstrEncParams->s16X[ChOffset+24+5];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_3_2*(SINT32)pstrEncParams->s16X[ChOffset+16+3];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_3_2*(SINT32)pstrEncParams->s16X[ChOffset+16+5];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_3_3*(SINT32)pstrEncParams->s16X[ChOffset+24+3];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_3_3*(SINT32)pstrEncParams->s16X[ChOffset+8+5];\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_3_4*(SINT32)pstrEncParams->s16X[ChOffset+32+3];\
    s32Temp2+=(SINT32)WIND_4_SUBBANDS_3_4*(SINT32)pstrEncParams->s16X[ChOffset+5];\
    pstrEncParams->s32DCTY[3]=(SINT32)(s32Temp);\
    pstrEncParams->s32DCTY[5]=(SINT32)(s32Temp2);\
}

#define WINDOW_ACCU_4_4 \
{\
    s32Temp=(SINT32)WIND_4_SUBBANDS_4_0*(SINT32)(pstrEncParams->s16X[ChOffset+4]+pstrEncParams->s16X[ChOffset+4+32]);\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_4_1*(SINT32)(pstrEncParams->s16X[ChOffset+4+8]+pstrEncParams->s16X[ChOffset+4+24]);\
    s32Temp+=(SINT32)WIND_4_SUBBANDS_4_2*(SINT32)pstrEncParams->s16X[ChOffset+4+16];\
    pstrEncParams->s32DCTY[4]=(SINT32)(s32Temp);\
}
#endif
#define WINDOW_PARTIAL_4 \
{\
    WINDOW_ACCU_4_0;     WINDOW_ACCU_4_1_7;\
    WINDOW_ACCU_4_2_6;   WINDOW_ACCU_4_3_5;\
    WINDOW_ACCU_4_4;\
}

#define WINDOW_PARTIAL_8 \
{\
    WINDOW_ACCU_8_0;         WINDOW_ACCU_8_1_15;\
    WINDOW_ACCU_8_2_14;      WINDOW_ACCU_8_3_13;\
    WINDOW_ACCU_8_4_12;      WINDOW_ACCU_8_5_11;\
    WINDOW_ACCU_8_6_10;      WINDOW_ACCU_8_7_9;\
    WINDOW_ACCU_8_8;\
}
#else
#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
#define WINDOW_ACCU_4(i) \
{\
    s64Temp=((SINT64)gas32CoeffFor4SBs[i] * (SINT64)pstrEncParams->s16X[ChOffset+i]);                                    \
    s64Temp+=((SINT64)gas32CoeffFor4SBs[(i+8)] * (SINT64)pstrEncParams->s16X[ChOffset+i+8]);                                    \
    s64Temp+=((SINT64)gas32CoeffFor4SBs[(i+16)] * (SINT64)pstrEncParams->s16X[ChOffset+i+16]);                                    \
    s64Temp+=((SINT64)gas32CoeffFor4SBs[(i+24)] * (SINT64)pstrEncParams->s16X[ChOffset+i+24]);                                    \
    s64Temp+=((SINT64)gas32CoeffFor4SBs[(i+32)] * (SINT64)pstrEncParams->s16X[ChOffset+i+32]);                                    \
    pstrEncParams->s32DCTY[i]=(SINT32)(s64Temp>>16);\
}
#else
#define WINDOW_ACCU_4(i) \
{\
    pstrEncParams->s32DCTY[i]=(gas32CoeffFor4SBs[i * 2] * pstrEncParams->s16X[ChOffset+i])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor4SBs[(i * 2) + 1]) * pstrEncParams->s16X[ChOffset+i]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor4SBs[(i+8) * 2] * pstrEncParams->s16X[ChOffset+i+8])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor4SBs[((i+8) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+8]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor4SBs[(i+16) * 2] * pstrEncParams->s16X[ChOffset+i+16])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor4SBs[((i+16) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+16]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor4SBs[(i+24) * 2] * pstrEncParams->s16X[ChOffset+i+24])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor4SBs[((i+24) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+24]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor4SBs[(i+32) * 2] * pstrEncParams->s16X[ChOffset+i+32])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor4SBs[((i+32) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+32]) >> 16);   \
}
#endif
#define WINDOW_PARTIAL_4 \
{\
    WINDOW_ACCU_4(0);      WINDOW_ACCU_4(1);\
    WINDOW_ACCU_4(2);      WINDOW_ACCU_4(3);\
    WINDOW_ACCU_4(4);      WINDOW_ACCU_4(5);\
    WINDOW_ACCU_4(6);      WINDOW_ACCU_4(7);\
}

#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
#define WINDOW_ACCU_8(i) \
{\
    s64Temp = ((((SINT64)gas32CoeffFor8SBs[i]      * (SINT64)pstrEncParams->s16X[ChOffset+i]   )));                 \
    s64Temp+= ((((SINT64)gas32CoeffFor8SBs[(i+16)] * (SINT64)pstrEncParams->s16X[ChOffset+i+16])));                 \
    s64Temp+= ((((SINT64)gas32CoeffFor8SBs[(i+32)] * (SINT64)pstrEncParams->s16X[ChOffset+i+32])));                 \
    s64Temp+= ((((SINT64)gas32CoeffFor8SBs[(i+48)] * (SINT64)pstrEncParams->s16X[ChOffset+i+48])));                 \
    s64Temp+= ((((SINT64)gas32CoeffFor8SBs[(i+64)] * (SINT64)pstrEncParams->s16X[ChOffset+i+64])));                 \
    pstrEncParams->s32DCTY[i]=(SINT32)(s64Temp>>16);\
}
#else
#define WINDOW_ACCU_8(i) \
{\
    pstrEncParams->s32DCTY[i]=(gas32CoeffFor8SBs[i * 2] * pstrEncParams->s16X[ChOffset+i])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor8SBs[(i * 2) + 1]) * pstrEncParams->s16X[ChOffset+i]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor8SBs[(i+16) * 2] * pstrEncParams->s16X[ChOffset+i+16])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor8SBs[((i+16) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+16]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor8SBs[(i+32) * 2] * pstrEncParams->s16X[ChOffset+i+32])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor8SBs[((i+32) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+32]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor8SBs[(i+48) * 2] * pstrEncParams->s16X[ChOffset+i+48])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor8SBs[((i+48) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+48]) >> 16);   \
    pstrEncParams->s32DCTY[i]+=(gas32CoeffFor8SBs[(i+64) * 2] * pstrEncParams->s16X[ChOffset+i+64])                                    \
            +  (((SINT32)(UINT16)(gas32CoeffFor8SBs[((i+64) * 2) + 1]) * pstrEncParams->s16X[ChOffset+i+64]) >> 16);   \
}
#endif
#define WINDOW_PARTIAL_8 \
{\
    WINDOW_ACCU_8(0);      WINDOW_ACCU_8(1);\
    WINDOW_ACCU_8(2);      WINDOW_ACCU_8(3);\
    WINDOW_ACCU_8(4);      WINDOW_ACCU_8(5);\
    WINDOW_ACCU_8(6);      WINDOW_ACCU_8(7);\
    WINDOW_ACCU_8(8);      WINDOW_ACCU_8(9);\
    WINDOW_ACCU_8(10);     WINDOW_ACCU_8(11);\
    WINDOW_ACCU_8(12);     WINDOW_ACCU_8(13);\
    WINDOW_ACCU_8(14);     WINDOW_ACCU_8(15);\
}
#endif
#endif

void SbcAnalysisFilter4(SBC_ENC_PARAMS *pstrEncParams)
{
    SINT16 *ps16PcmBuf;
    SINT32 *ps32SbBuf;
    SINT32  s32Blk,s32Ch;
    SINT32  s32NumOfChannels, s32NumOfBlocks;
    SINT32 i,*ps32X,*ps32X2;
    SINT32 Offset,Offset2,ChOffset;
#if (SBC_ARM_ASM_OPT==TRUE)
    SINT32 s32Hi,s32Hi2;
#else
#if (SBC_IPAQ_OPT==TRUE)
#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
    SINT64 s64Temp,s64Temp2;
#else
	SINT32 s32Temp,s32Temp2;
#endif
#else

#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
    SINT64 s64Temp;
#endif

#endif
#endif

    s32NumOfChannels = pstrEncParams->s16NumOfChannels;
    s32NumOfBlocks   = pstrEncParams->s16NumOfBlocks;

    ps16PcmBuf = pstrEncParams->ps16NextPcmBuffer;

    ps32SbBuf  = pstrEncParams->s32SbBuffer;
    Offset2=(SINT32)(pstrEncParams->EncMaxShiftCounter+40);

    for (s32Blk=0; s32Blk <s32NumOfBlocks; s32Blk++)
    {
        Offset=(SINT32)(pstrEncParams->EncMaxShiftCounter-pstrEncParams->ShiftCounter);

        if (s32NumOfChannels==1)
        {
            pstrEncParams->s16X[3+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[2+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[1+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[0+Offset] = *ps16PcmBuf;   ps16PcmBuf++;

        }
        else
        {
            pstrEncParams->s16X[3+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+3+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[2+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+2+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[1+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+1+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[0+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+0+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
        }
        for (s32Ch=0;s32Ch<s32NumOfChannels;s32Ch++)
        {
            ChOffset=(s32Ch*Offset2)+Offset;

            WINDOW_PARTIAL_4

            SBC_FastIDCT4(pstrEncParams->s32DCTY, ps32SbBuf);
            ps32SbBuf +=SUB_BANDS_4;
        }
        if (s32NumOfChannels==1)
        {
            if (pstrEncParams->ShiftCounter>=pstrEncParams->EncMaxShiftCounter)
            {
                SHIFTUP_X4;
                pstrEncParams->ShiftCounter=0;
            }
            else
            {
                pstrEncParams->ShiftCounter+=SUB_BANDS_4;
            }
        }
        else
        {
            if (pstrEncParams->ShiftCounter>=pstrEncParams->EncMaxShiftCounter)
            {
                SHIFTUP_X4_2;
                pstrEncParams->ShiftCounter=0;
            }
            else
            {
                pstrEncParams->ShiftCounter+=SUB_BANDS_4;
            }
        }
    }
}

void SbcAnalysisFilter8 (SBC_ENC_PARAMS *pstrEncParams)
{
    SINT16 *ps16PcmBuf;
    SINT32 *ps32SbBuf;
    SINT32  s32Blk,s32Ch;
    SINT32 Offset,Offset2;
    SINT32  s32NumOfChannels, s32NumOfBlocks;
    SINT32 i,*ps32X,*ps32X2;
    SINT32 ChOffset;
#if (SBC_ARM_ASM_OPT==TRUE)
    SINT32 s32Hi,s32Hi2;
#else
#if (SBC_IPAQ_OPT==TRUE)
#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
    SINT64 s64Temp,s64Temp2;
#else
	SINT32 s32Temp,s32Temp2;
#endif
#else
#if (SBC_IS_64_MULT_IN_WINDOW_ACCU == TRUE)
    SINT64 s64Temp;
#endif
#endif
#endif

    s32NumOfChannels = pstrEncParams->s16NumOfChannels;
    s32NumOfBlocks   = pstrEncParams->s16NumOfBlocks;

    ps16PcmBuf = pstrEncParams->ps16NextPcmBuffer;

    ps32SbBuf  = pstrEncParams->s32SbBuffer;
    Offset2=(SINT32)(pstrEncParams->EncMaxShiftCounter+80);
    for (s32Blk=0; s32Blk <s32NumOfBlocks; s32Blk++)
    {
        Offset=(SINT32)(pstrEncParams->EncMaxShiftCounter-pstrEncParams->ShiftCounter);

        if (s32NumOfChannels==1)
        {
            pstrEncParams->s16X[7+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[6+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[5+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[4+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[3+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[2+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[1+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
            pstrEncParams->s16X[0+Offset] = *ps16PcmBuf;   ps16PcmBuf++;
        }
        else
        {
            pstrEncParams->s16X[7+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+7+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[6+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+6+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[5+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+5+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[4+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+4+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[3+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+3+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[2+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+2+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[1+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+1+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
            pstrEncParams->s16X[0+Offset] = *ps16PcmBuf;        ps16PcmBuf++;
            pstrEncParams->s16X[Offset2+0+Offset] = *ps16PcmBuf;     ps16PcmBuf++;
        }
        for (s32Ch=0;s32Ch<s32NumOfChannels;s32Ch++)
        {
            ChOffset=(s32Ch*Offset2)+Offset;

            WINDOW_PARTIAL_8

            SBC_FastIDCT8 (pstrEncParams->s32DCTY, ps32SbBuf);

            ps32SbBuf +=SUB_BANDS_8;
        }
        if (s32NumOfChannels==1)
        {
            if (pstrEncParams->ShiftCounter>=pstrEncParams->EncMaxShiftCounter)
            {
                SHIFTUP_X8;
                pstrEncParams->ShiftCounter=0;
            }
            else
            {
                pstrEncParams->ShiftCounter+=SUB_BANDS_8;
            }
        }
        else
        {
            if (pstrEncParams->ShiftCounter>=pstrEncParams->EncMaxShiftCounter)
            {
                SHIFTUP_X8_2;
                pstrEncParams->ShiftCounter=0;
            }
            else
            {
                pstrEncParams->ShiftCounter+=SUB_BANDS_8;
            }
        }
    }
}

void SbcAnalysisInit (SBC_ENC_PARAMS *pstrEncParams)
{
    pstrEncParams->ShiftCounter=0;

    pstrEncParams->s16X = (SINT16*) (pstrEncParams->s32X);
    memset(pstrEncParams->s16X,0,ENC_VX_BUFFER_SIZE*sizeof(SINT16));
    memset(pstrEncParams->s32DCTY, 0, sizeof(pstrEncParams->s32DCTY));
}

// ----- bluedroid/encoder/srce/sbc_enc_bit_alloc_mono.c -----


const SINT16 sbc_enc_as16Offset4[4][4] = {  {-1, 0, 0, 0}, {-2, 0, 0, 1},
                                    {-2, 0, 0, 1}, {-2, 0, 0, 1} };
const SINT16 sbc_enc_as16Offset8[4][8] = {  {-2, 0, 0, 0, 0, 0, 0, 1},
                                    {-3, 0, 0, 0, 0, 0, 1, 2},
                                    {-4, 0, 0, 0, 0, 0, 1, 2},
                                    {-4, 0, 0, 0, 0, 0, 1, 2} };

void sbc_enc_bit_alloc_mono(SBC_ENC_PARAMS *pstrCodecParams)
{
    SINT32 s32MaxBitNeed;
    SINT32 s32BitCount;
    SINT32 s32SliceCount;
    SINT32 s32BitSlice;
    SINT32 s32Sb;
    SINT32 s32Ch;
    SINT16 *ps16BitNeed;
    SINT32 s32Loudness;
    SINT16 *ps16GenBufPtr;
    SINT16 *ps16GenArrPtr;
    SINT16 *ps16GenTabPtr;
    SINT32  s32NumOfSubBands = pstrCodecParams->s16NumOfSubBands;

    ps16BitNeed = pstrCodecParams->s16ScartchMemForBitAlloc;

    for (s32Ch = 0; s32Ch < pstrCodecParams->s16NumOfChannels; s32Ch++)
    {
        ps16GenBufPtr = ps16BitNeed + (s32Ch*s32NumOfSubBands);
        ps16GenArrPtr = pstrCodecParams->as16Bits+(s32Ch*SBC_MAX_NUM_OF_SUBBANDS);

        if (pstrCodecParams->s16AllocationMethod == SBC_SNR)
        {
            ps16BitNeed = pstrCodecParams->as16ScaleFactor;
            ps16GenBufPtr = ps16BitNeed + (s32Ch * s32NumOfSubBands);
        }
        else
        {
            ps16GenBufPtr = ps16BitNeed + (s32Ch*s32NumOfSubBands);
            if(s32NumOfSubBands == 4)
            {
                ps16GenTabPtr = (SINT16 *)
                    sbc_enc_as16Offset4[pstrCodecParams->s16SamplingFreq];
            }
            else
            {
                ps16GenTabPtr = (SINT16 *)
                    sbc_enc_as16Offset8[pstrCodecParams->s16SamplingFreq];
            }
            for(s32Sb=0; s32Sb<s32NumOfSubBands; s32Sb++)
            {
                if(pstrCodecParams->as16ScaleFactor[(s32Ch*s32NumOfSubBands)+s32Sb] == 0)
                    *(ps16GenBufPtr) = -5;
                else
                {
                    s32Loudness =
                        (SINT32)(pstrCodecParams->as16ScaleFactor[(s32Ch*s32NumOfSubBands)+s32Sb]
                                                            - *ps16GenTabPtr);
                    if(s32Loudness > 0)
                        *(ps16GenBufPtr) = (SINT16)(s32Loudness >>1);
                    else
                        *(ps16GenBufPtr) = (SINT16)s32Loudness;
                }
                ps16GenBufPtr++;
                ps16GenTabPtr++;
            }

        }

        s32MaxBitNeed = 0;
        ps16GenBufPtr = ps16BitNeed + (s32Ch*s32NumOfSubBands);
        for(s32Sb=0; s32Sb<s32NumOfSubBands; s32Sb++)
        {
            if( *(ps16GenBufPtr) > s32MaxBitNeed)
                s32MaxBitNeed = *(ps16GenBufPtr);

            ps16GenBufPtr++;
        }
        ps16GenBufPtr = ps16BitNeed + (s32Ch*s32NumOfSubBands);

        s32BitSlice = s32MaxBitNeed + 1;
        s32BitCount = pstrCodecParams->s16BitPool;
        s32SliceCount = 0;
        do
        {
            s32BitSlice --;
            s32BitCount -= s32SliceCount;
            s32SliceCount = 0;

            for(s32Sb=0; s32Sb<s32NumOfSubBands; s32Sb++)
            {
                if( (((*ps16GenBufPtr-s32BitSlice)< 16) && ((*ps16GenBufPtr-s32BitSlice) >= 1)))
                {
                    if((*ps16GenBufPtr-s32BitSlice) == 1)
                        s32SliceCount+=2;
                    else
                        s32SliceCount++;
                }
                ps16GenBufPtr++;

            }
            ps16GenBufPtr = ps16BitNeed + (s32Ch*s32NumOfSubBands);
        }while((s32BitCount-s32SliceCount)>0);

        if(s32BitCount == 0)
        {
            s32BitCount -= s32SliceCount;
            s32BitSlice --;
        }

        ps16GenArrPtr = pstrCodecParams->as16Bits+(s32Ch*s32NumOfSubBands);
        ps16GenBufPtr = ps16BitNeed + (s32Ch*s32NumOfSubBands);
        for(s32Sb=0; s32Sb<s32NumOfSubBands; s32Sb++)
        {
            if(*(ps16GenBufPtr) < (s32BitSlice+2))
                *(ps16GenArrPtr) = 0;
            else
                *(ps16GenArrPtr) = ((*(ps16GenBufPtr)-s32BitSlice)<16) ?
                    (SINT16)(*(ps16GenBufPtr)-s32BitSlice) : 16;

            ps16GenBufPtr++;
            ps16GenArrPtr++;
        }
        ps16GenArrPtr = pstrCodecParams->as16Bits+(s32Ch*s32NumOfSubBands);
        ps16GenBufPtr = ps16BitNeed + (s32Ch*s32NumOfSubBands);

        s32Sb=0;
        while( (s32BitCount > 0) && (s32Sb < s32NumOfSubBands) )
        {
            if( (*(ps16GenArrPtr) >= 2) && (*(ps16GenArrPtr) < 16) )
            {
                (*(ps16GenArrPtr))++;
                s32BitCount--;
            }
            else if( (*(ps16GenBufPtr) == (s32BitSlice+1)) &&
                (s32BitCount > 1) )
            {
                *(ps16GenArrPtr) = 2;
                s32BitCount -= 2;
            }
            s32Sb++;
            ps16GenArrPtr++;
            ps16GenBufPtr++;
        }
        ps16GenArrPtr = pstrCodecParams->as16Bits+(s32Ch*s32NumOfSubBands);

        s32Sb=0;
        while( (s32BitCount > 0) && (s32Sb < s32NumOfSubBands) )
        {
            if( *(ps16GenArrPtr) < 16)
            {
                (*(ps16GenArrPtr))++;
                s32BitCount--;
            }
            s32Sb++;
            ps16GenArrPtr++;
        }
    }
}


// ----- bluedroid/encoder/srce/sbc_enc_bit_alloc_ste.c -----


extern const SINT16 sbc_enc_as16Offset4[4][4];
extern const SINT16 sbc_enc_as16Offset8[4][8];

void sbc_enc_bit_alloc_ste(SBC_ENC_PARAMS *pstrCodecParams)
{

    SINT32 s32MaxBitNeed;
    SINT32 s32BitCount;
    SINT32 s32SliceCount;
    SINT32 s32BitSlice;
    SINT32 s32Sb;
    SINT32 s32Ch;
    SINT16 *ps16BitNeed;
    SINT32 s32Loudness;
    SINT16 *ps16GenBufPtr,*pas16ScaleFactor;
    SINT16 *ps16GenArrPtr;
    SINT16 *ps16GenTabPtr;
    SINT32  s32NumOfSubBands = pstrCodecParams->s16NumOfSubBands;
    SINT32  s32BitPool       = pstrCodecParams->s16BitPool;

    if (pstrCodecParams->s16AllocationMethod == SBC_SNR)
    {
        ps16BitNeed   = pstrCodecParams->as16ScaleFactor;
        s32MaxBitNeed = pstrCodecParams->s16MaxBitNeed;
    }
    else
    {
        ps16BitNeed   = pstrCodecParams->s16ScartchMemForBitAlloc;
        pas16ScaleFactor=pstrCodecParams->as16ScaleFactor;
        s32MaxBitNeed = 0;
        ps16GenBufPtr = ps16BitNeed;
        for (s32Ch = 0; s32Ch < 2; s32Ch++)
        {
            if (s32NumOfSubBands == 4)
            {
                ps16GenTabPtr = (SINT16 *)sbc_enc_as16Offset4[pstrCodecParams->s16SamplingFreq];
            }
            else
            {
                ps16GenTabPtr = (SINT16 *)sbc_enc_as16Offset8[pstrCodecParams->s16SamplingFreq];
            }

            for (s32Sb = 0; s32Sb < s32NumOfSubBands; s32Sb++)
            {
                if (*pas16ScaleFactor == 0)
                    *ps16GenBufPtr = -5;
                else
                {
                    s32Loudness = (SINT32)(*pas16ScaleFactor - *ps16GenTabPtr);

                    if (s32Loudness > 0)
                        *ps16GenBufPtr = (SINT16)(s32Loudness >> 1);
                    else
                        *ps16GenBufPtr = (SINT16)s32Loudness;
                }

                if (*ps16GenBufPtr > s32MaxBitNeed)
                    s32MaxBitNeed = *ps16GenBufPtr;
                pas16ScaleFactor++;
                ps16GenBufPtr++;
                ps16GenTabPtr++;
            }
        }
    }

    s32BitSlice = s32MaxBitNeed + 1;
    s32BitCount = s32BitPool;
    s32SliceCount = 0;
    do
    {
        s32BitSlice --;
        s32BitCount -= s32SliceCount;
        s32SliceCount = 0;
        ps16GenBufPtr = ps16BitNeed;

        for (s32Sb = 0; s32Sb < (2*s32NumOfSubBands); s32Sb++)
        {
            if ( (*ps16GenBufPtr >= (s32BitSlice + 1)) && (*ps16GenBufPtr < (s32BitSlice + 16)) )
            {
                if (*(ps16GenBufPtr) == (s32BitSlice+1))
                    s32SliceCount += 2;
                else
                    s32SliceCount++;
            }
            ps16GenBufPtr++;
        }
    } while ((s32BitCount-s32SliceCount)>0);

    if ((s32BitCount-s32SliceCount) == 0)
    {
        s32BitCount -= s32SliceCount;
        s32BitSlice --;
    }

    ps16GenBufPtr = ps16BitNeed;
    ps16GenArrPtr = pstrCodecParams->as16Bits;
    for (s32Ch = 0; s32Ch < 2; s32Ch++)
    {
        for (s32Sb = 0; s32Sb < s32NumOfSubBands; s32Sb++)
        {
            if (*ps16GenBufPtr < (s32BitSlice+2))
                *ps16GenArrPtr = 0;
            else
                *ps16GenArrPtr = ((*(ps16GenBufPtr)-s32BitSlice) < 16) ?
                                        (SINT16)(*(ps16GenBufPtr)-s32BitSlice):16;
            ps16GenBufPtr++;
            ps16GenArrPtr++;
        }
    }

    s32Ch=0;
    s32Sb=0;
    ps16GenBufPtr = ps16BitNeed;
    ps16GenArrPtr -= 2*s32NumOfSubBands;

    while ( (s32BitCount > 0) && (s32Sb < s32NumOfSubBands) )
    {
        if ( (*(ps16GenArrPtr) >= 2) && (*(ps16GenArrPtr) < 16) )
        {
            (*(ps16GenArrPtr))++;
            s32BitCount--;
        }
        else if ((*ps16GenBufPtr == (s32BitSlice+1)) && (s32BitCount > 1))
        {
            *(ps16GenArrPtr) = 2;
            s32BitCount -= 2;
        }
        if(s32Ch == 1)
        {
            s32Ch = 0;
            s32Sb++;
            ps16GenBufPtr = ps16BitNeed+s32Sb;
            ps16GenArrPtr = pstrCodecParams->as16Bits+s32Sb;

        }
        else
        {
            s32Ch =1;
            ps16GenBufPtr = ps16BitNeed+s32NumOfSubBands+s32Sb;
            ps16GenArrPtr = pstrCodecParams->as16Bits+s32NumOfSubBands+s32Sb;
        }
    }

    s32Ch=0;
    s32Sb=0;
    ps16GenArrPtr = pstrCodecParams->as16Bits;

    while ((s32BitCount >0) && (s32Sb < s32NumOfSubBands))
    {
        if(*(ps16GenArrPtr) < 16)
        {
            (*(ps16GenArrPtr))++;
            s32BitCount--;
        }
        if (s32Ch == 1)
        {
            s32Ch = 0;
            s32Sb++;
            ps16GenArrPtr = pstrCodecParams->as16Bits+s32Sb;
        }
        else
        {
            s32Ch = 1;
            ps16GenArrPtr = pstrCodecParams->as16Bits+s32NumOfSubBands+s32Sb;
        }
    }
}


// ----- bluedroid/encoder/srce/sbc_packing.c -----

#if (SBC_ARM_ASM_OPT==TRUE)
#define Mult32(s32In1,s32In2,s32OutLow)                                                 \
{                                                                                       \
   __asm                                                                                \
   {                                                                                    \
        MUL s32OutLow,s32In1,s32In2;                                                    \
    }                                                                                   \
}
#define Mult64(s32In1, s32In2, s32OutLow, s32OutHi)                                     \
{                                                                                       \
    __asm													        					\
    {														    						\
        SMULL s32OutLow,s32OutHi,s32In1,s32In2          	    						\
    }														    						\
}
#else
#define Mult32(s32In1,s32In2,s32OutLow) s32OutLow=(SINT32)s32In1*(SINT32)s32In2;
#define Mult64(s32In1, s32In2, s32OutLow, s32OutHi)                                     \
{                                                                                       \
	s32OutLow   = ((SINT32)(UINT16)s32In1  * (UINT16)s32In2);                           \
	s32TempVal2 = (SINT32)((s32In1 >> 16) * (UINT16)s32In2);                            \
	s32Carry    = ( (((UINT32)(s32OutLow)>>16)&0xFFFF) +                                \
										+ (s32TempVal2 & 0xFFFF) ) >> 16;               \
	s32OutLow   += (s32TempVal2 << 16);                                                 \
	s32OutHi     = (s32TempVal2 >> 16) + s32Carry;                                      \
}
#endif

void EncPacking(SBC_ENC_PARAMS *pstrEncParams)
{
    UINT8       *pu8PacketPtr;
    UINT8 Temp;
    SINT32      s32Blk;
    SINT32      s32Ch;
    SINT32      s32Sb;
    SINT32 s32PresentBit;

    SINT32 s32LoopCountJ;
    UINT32 u32QuantizedSbValue,u32QuantizedSbValue0;
    SINT32 s32LoopCount;
    UINT8 u8XoredVal;
    UINT8 u8CRC;
    SINT16 *ps16GenPtr;
    SINT32 s32NumOfBlocks;
    SINT32 s32NumOfSubBands = pstrEncParams->s16NumOfSubBands;
    SINT32 s32NumOfChannels = pstrEncParams->s16NumOfChannels;
	UINT32 u32SfRaisedToPow2;
    SINT16 *ps16ScfPtr;
    SINT32 *ps32SbPtr;
	UINT16 u16Levels;
	SINT32 s32Temp1;
	SINT32 s32Low;
#if (SBC_IS_64_MULT_IN_QUANTIZER==TRUE)
	SINT32 s32Hi1,s32Low1,s32Carry,s32TempVal2,s32Hi, s32Temp2;
#endif

    pu8PacketPtr    = pstrEncParams->pu8NextPacket;

    uint8_t * reserved_ptr = NULL;
    if (pstrEncParams->mSBCEnabled){
        *pu8PacketPtr++ = (UINT8)0xAD;
        reserved_ptr = pu8PacketPtr;
    } else {
        *pu8PacketPtr++ = (UINT8)0x9C;
    }

    *pu8PacketPtr++=(UINT8)(pstrEncParams->FrameHeader);

    *pu8PacketPtr = (UINT8)(pstrEncParams->s16BitPool & 0x00FF);
    pu8PacketPtr += 2;

    s32PresentBit = 8;
    Temp=0;
#if (SBC_JOINT_STE_INCLUDED == TRUE)
    if (pstrEncParams->s16ChannelMode == SBC_JOINT_STEREO)
    {

        for (s32Sb = 0; s32Sb < s32NumOfSubBands; s32Sb++)
        {
            Temp <<= 1;
            Temp |= pstrEncParams->as16Join[s32Sb];
        }

        if (s32NumOfSubBands == SUB_BANDS_4)
        {
            s32PresentBit = 4;
        }
        else
        {
            *(pu8PacketPtr++)=Temp;
            Temp = 0;
        }
    }
#endif

    ps16GenPtr = pstrEncParams->as16ScaleFactor;
    s32Sb=s32NumOfChannels*s32NumOfSubBands;

    for (s32Ch = s32Sb; s32Ch >0; s32Ch--)
    {
        Temp<<= 4;
        Temp |= *ps16GenPtr++;

        if(s32PresentBit == 4)
        {
            s32PresentBit = 8;
            *(pu8PacketPtr++)=Temp;
            Temp = 0;
        }
        else
        {
            s32PresentBit = 4;
        }
    }

    ps32SbPtr   = pstrEncParams->s32SbBuffer;

    s32NumOfBlocks= pstrEncParams->s16NumOfBlocks;
    for (s32Blk = s32NumOfBlocks-1; s32Blk >=0; s32Blk--)
    {
        ps16GenPtr  = pstrEncParams->as16Bits;
        ps16ScfPtr  = pstrEncParams->as16ScaleFactor;
        for (s32Ch = s32Sb-1; s32Ch >= 0; s32Ch--)
        {
            s32LoopCount = *ps16GenPtr++;
            if (s32LoopCount != 0)
            {
#if (SBC_IS_64_MULT_IN_QUANTIZER==TRUE)

                u32SfRaisedToPow2 = ((UINT32)1 << ((*ps16ScfPtr)+1));
                u16Levels = (UINT16)(((UINT32)1 << s32LoopCount) - 1);

                s32Temp1 = (*ps32SbPtr >> 2) + (u32SfRaisedToPow2 << 12);
                s32Temp2 = u16Levels;

                Mult64 (s32Temp1, s32Temp2, s32Low, s32Hi);

                s32Low1   = s32Low >> ((*ps16ScfPtr)+2);
                s32Low1  &= ((UINT32)1 << (32 - ((*ps16ScfPtr)+2))) - 1;
                s32Hi1    = s32Hi << (32 - ((*ps16ScfPtr) +2));

                u32QuantizedSbValue0 = (UINT16)((s32Low1 | s32Hi1) >> 12);
#else

                u32SfRaisedToPow2 = ((UINT32)1 << *ps16ScfPtr);
                u16Levels = (UINT16)(((UINT32)1 << s32LoopCount)-1);

                s32Temp1 = (*ps32SbPtr >> 15) + u32SfRaisedToPow2;
                Mult32(s32Temp1,u16Levels,s32Low);
                s32Low>>= (*ps16ScfPtr+1);
                u32QuantizedSbValue0 = (UINT16)s32Low;
#endif

                u32QuantizedSbValue = u32QuantizedSbValue0;

                if(s32PresentBit >= s32LoopCount)
                {
                    Temp <<= s32LoopCount;
                    Temp |= u32QuantizedSbValue;
                    s32PresentBit -= s32LoopCount;
                }
                else
                {
                    while (s32PresentBit < s32LoopCount)
                    {
                        s32LoopCount -= s32PresentBit;
                        u32QuantizedSbValue >>= s32LoopCount;

                        Temp <<= s32PresentBit;

                        Temp |= u32QuantizedSbValue ;

                        u32QuantizedSbValue=u32QuantizedSbValue0;

                        *(pu8PacketPtr++)=Temp;
                        Temp = 0;
                        s32PresentBit = 8;
                    }
                    Temp <<= s32LoopCount;

                    Temp |= u32QuantizedSbValue;

                    s32PresentBit -= s32LoopCount;
                }
            }
            ps16ScfPtr++;
            ps32SbPtr++;
        }
    }

    Temp <<= s32PresentBit;
    *pu8PacketPtr=Temp;
    pstrEncParams->u16PacketLength= (uint16_t)(pu8PacketPtr-pstrEncParams->pu8NextPacket)+1;

    pu8PacketPtr = pstrEncParams->pu8NextPacket+1;
    u8CRC = 0x0F;
    s32LoopCount = s32Sb >> 1;

    if (reserved_ptr){

        *reserved_ptr++ = 0;
        *reserved_ptr++ = 0;
    }

    Temp=*pu8PacketPtr;
    for (s32Ch=1; s32Ch < (s32LoopCount+4); s32Ch++)
    {

        if (s32Ch != 3)
        {
            for (s32LoopCountJ=7; s32LoopCountJ>=0; s32LoopCountJ--)
            {
                u8XoredVal = ((u8CRC >> 7) & 0x01) ^((Temp >> s32LoopCountJ) & 0x01);
                u8CRC <<= 1;
                u8CRC ^= (u8XoredVal * 0x1D);
                u8CRC &= 0xFF;
            }
        }
        Temp=*(++pu8PacketPtr);
    }

    if (pstrEncParams->s16ChannelMode == SBC_JOINT_STEREO)
    {
        for (s32LoopCountJ = 7; s32LoopCountJ >= (8 - s32NumOfSubBands); s32LoopCountJ--)
        {
            u8XoredVal = ((u8CRC >> 7) & 0x01) ^((Temp >> s32LoopCountJ) & 0x01);
            u8CRC <<= 1;
            u8CRC ^= (u8XoredVal * 0x1D);
            u8CRC &= 0xFF;
        }
    }

    pu8PacketPtr = pstrEncParams->pu8NextPacket;
    pu8PacketPtr += 3;
    *pu8PacketPtr = u8CRC;
    pstrEncParams->pu8NextPacket+=pstrEncParams->u16PacketLength;
}


// ----- bluedroid/encoder/srce/sbc_encoder.c -----

SINT16 EncMaxShiftCounter;

#if (SBC_JOINT_STE_INCLUDED == TRUE)
SINT32   s32LRDiff[SBC_MAX_NUM_OF_BLOCKS]    = {0};
SINT32   s32LRSum[SBC_MAX_NUM_OF_BLOCKS]     = {0};
#endif

void SBC_Encoder(SBC_ENC_PARAMS *pstrEncParams)
{
    SINT32 s32Ch;
    SINT32 s32Sb;
    UINT32 u32Count, maxBit = 0;
    SINT32 s32MaxValue;

    SINT16 *ps16ScfL;
    SINT32 *SbBuffer;
    SINT32 s32Blk;
    SINT32  s32NumOfBlocks   = pstrEncParams->s16NumOfBlocks;
#if (SBC_JOINT_STE_INCLUDED == TRUE)
    SINT32 s32MaxValue2;
    UINT32 u32CountSum,u32CountDiff;
    SINT32 *pSum, *pDiff;
#endif
    SINT32  s32NumOfSubBands = pstrEncParams->s16NumOfSubBands;

    pstrEncParams->pu8NextPacket = pstrEncParams->pu8Packet;

#if (SBC_NO_PCM_CPY_OPTION == TRUE)
    pstrEncParams->ps16NextPcmBuffer = pstrEncParams->ps16PcmBuffer;
#else
    pstrEncParams->ps16NextPcmBuffer  = pstrEncParams->as16PcmBuffer;
#endif
    do
    {

        if (s32NumOfSubBands == 4)
            SbcAnalysisFilter4(pstrEncParams);
        else
            SbcAnalysisFilter8(pstrEncParams);

        ps16ScfL = pstrEncParams->as16ScaleFactor;
        s32Ch=pstrEncParams->s16NumOfChannels*s32NumOfSubBands;

            pstrEncParams->ps16NextPcmBuffer+=s32Ch*s32NumOfBlocks;

        for (s32Sb=0; s32Sb<s32Ch; s32Sb++)
        {
            SbBuffer=pstrEncParams->s32SbBuffer+s32Sb;
            s32MaxValue=0;
            for (s32Blk=s32NumOfBlocks;s32Blk>0;s32Blk--)
            {
                if (s32MaxValue<abs32(*SbBuffer))
                    s32MaxValue=abs32(*SbBuffer);
                SbBuffer+=s32Ch;
            }

            u32Count = (s32MaxValue > 0x800000) ? 9 : 0;

            for ( ; u32Count < 15; u32Count++)
            {
                if (s32MaxValue <= (SINT32)(0x8000 << u32Count))
                    break;
            }
            *ps16ScfL++ = (SINT16)u32Count;

            if (u32Count > maxBit)
                maxBit = u32Count;
        }

#if (SBC_JOINT_STE_INCLUDED == TRUE)
        if (pstrEncParams->s16ChannelMode == SBC_JOINT_STEREO)
        {

            ps16ScfL = pstrEncParams->as16ScaleFactor ;

            for (s32Sb = 0; s32Sb < (s32NumOfSubBands-1); s32Sb++)
            {
                SbBuffer=pstrEncParams->s32SbBuffer+s32Sb;
                s32MaxValue2=0;
                s32MaxValue=0;
                pSum       = s32LRSum;
                pDiff      = s32LRDiff;
                for (s32Blk=0;s32Blk<s32NumOfBlocks;s32Blk++)
                {
                    *pSum=(*SbBuffer+*(SbBuffer+s32NumOfSubBands))>>1;
                    if (abs32(*pSum)>s32MaxValue)
                        s32MaxValue=abs32(*pSum);
                    pSum++;
                    *pDiff=(*SbBuffer-*(SbBuffer+s32NumOfSubBands))>>1;
                    if (abs32(*pDiff)>s32MaxValue2)
                        s32MaxValue2=abs32(*pDiff);
                    pDiff++;
                    SbBuffer+=s32Ch;
                }
                u32Count = (s32MaxValue > 0x800000) ? 9 : 0;
                for ( ; u32Count < 15; u32Count++)
                {
                    if (s32MaxValue <= (SINT32)(0x8000 << u32Count))
                        break;
                }
                u32CountSum=u32Count;
                u32Count = (s32MaxValue2 > 0x800000) ? 9 : 0;
                for ( ; u32Count < 15; u32Count++)
                {
                    if (s32MaxValue2 <= (SINT32)(0x8000 << u32Count))
                        break;
                }
                u32CountDiff=u32Count;
                if ( (*ps16ScfL + *(ps16ScfL+s32NumOfSubBands)) > (SINT16)(u32CountSum + u32CountDiff) )
                {

                    if (u32CountSum > maxBit)
                        maxBit = u32CountSum;

                    if (u32CountDiff > maxBit)
                        maxBit = u32CountDiff;

                    *ps16ScfL = (SINT16)u32CountSum;
                    *(ps16ScfL+s32NumOfSubBands) = (SINT16)u32CountDiff;

                    SbBuffer=pstrEncParams->s32SbBuffer+s32Sb;
                    pSum       = s32LRSum;
                    pDiff      = s32LRDiff;

                    for (s32Blk = 0; s32Blk < s32NumOfBlocks; s32Blk++)
                    {
                        *SbBuffer = *pSum;
                        *(SbBuffer+s32NumOfSubBands) = *pDiff;

                        SbBuffer += s32NumOfSubBands<<1;
                        pSum++;
                        pDiff++;
                    }

                    pstrEncParams->as16Join[s32Sb] = 1;
                }
                else
                {
                    pstrEncParams->as16Join[s32Sb] = 0;
                }
                ps16ScfL++;
            }
            pstrEncParams->as16Join[s32Sb] = 0;
        }
#endif

        pstrEncParams->s16MaxBitNeed = (SINT16)maxBit;

        if ((pstrEncParams->s16ChannelMode == SBC_STEREO) || (pstrEncParams->s16ChannelMode == SBC_JOINT_STEREO))
            sbc_enc_bit_alloc_ste(pstrEncParams);
        else
            sbc_enc_bit_alloc_mono(pstrEncParams);

        EncPacking(pstrEncParams);
    }
    while(--(pstrEncParams->u8NumPacketToEncode));

    pstrEncParams->u8NumPacketToEncode = 1;

}

void SBC_Encoder_Init(SBC_ENC_PARAMS *pstrEncParams)
{

    SINT16 s16Bitpool;

    UINT16 HeaderParams;

    pstrEncParams->u8NumPacketToEncode = 1;

    if (pstrEncParams->s16ChannelMode == SBC_MONO)
        pstrEncParams->s16NumOfChannels = 1;
    else
        pstrEncParams->s16NumOfChannels = 2;

    if ( (pstrEncParams->s16ChannelMode == SBC_JOINT_STEREO)
        ||  (pstrEncParams->s16ChannelMode == SBC_STEREO) )
    {

        s16Bitpool = pstrEncParams->s16BitPool;

        if(pstrEncParams->s16NumOfSubBands == 8)
            pstrEncParams->s16BitPool = (s16Bitpool > 255) ? 255 : s16Bitpool;
        else
            pstrEncParams->s16BitPool = (s16Bitpool > 128) ? 128 : s16Bitpool;
    }
    else
    {
        if (!pstrEncParams->mSBCEnabled){

            s16Bitpool = pstrEncParams->s16BitPool;

            pstrEncParams->s16BitPool = (s16Bitpool >
                (16 * pstrEncParams->s16NumOfSubBands))
                ? (16*pstrEncParams->s16NumOfSubBands) : s16Bitpool;
        }
    }

    if (pstrEncParams->s16BitPool < 0)
        pstrEncParams->s16BitPool = 0;

    HeaderParams = ((pstrEncParams->s16SamplingFreq & 3)<< 6);

    HeaderParams |= (((pstrEncParams->s16NumOfBlocks -4) & 12) << 2);

    HeaderParams |= ((pstrEncParams->s16ChannelMode & 3)<< 2);

    HeaderParams |= ((pstrEncParams->s16AllocationMethod & 1)<< 1);
    HeaderParams |= ((pstrEncParams->s16NumOfSubBands >> 3) & 1);
    pstrEncParams->FrameHeader=HeaderParams;

    if (pstrEncParams->s16NumOfSubBands==4)
    {
        if (pstrEncParams->s16NumOfChannels==1)
            pstrEncParams->EncMaxShiftCounter=((ENC_VX_BUFFER_SIZE-(4*10))>>2)<<2;
        else
            pstrEncParams->EncMaxShiftCounter=((ENC_VX_BUFFER_SIZE-(4*10*2))>>3)<<2;
    }
    else
    {
        if (pstrEncParams->s16NumOfChannels==1)
            pstrEncParams->EncMaxShiftCounter=((ENC_VX_BUFFER_SIZE-(8*10))>>3)<<3;
        else
            pstrEncParams->EncMaxShiftCounter=((ENC_VX_BUFFER_SIZE-(8*10*2))>>4)<<3;
    }

    SbcAnalysisInit(pstrEncParams);
}

} // namespace ds_sbc

#ifdef _MSC_VER
#pragma warning(pop)
#endif

// ----- Обёртка под интерфейс DarkSoleil -----
namespace {
    // Состояние фильтра живёт здесь: в программе ровно один SbcEncoder.
    ds_sbc::SBC_ENC_PARAMS g_enc;
    constexpr size_t FRAME_BYTES = 118;
}

SbcEncoder::SbcEncoder() {
    Reset();
}

void SbcEncoder::Reset() {
    std::memset(&g_enc, 0, sizeof(g_enc));
    g_enc.s16SamplingFreq = SBC_sf44100;
    g_enc.s16ChannelMode = SBC_STEREO;      // совпадает с AVDTP SetConfiguration (0x22)
    g_enc.s16NumOfSubBands = 8;
    g_enc.s16NumOfBlocks = 16;
    g_enc.s16AllocationMethod = SBC_LOUDNESS;
    g_enc.s16BitPool = 53;
    g_enc.mSBCEnabled = 0;
    ds_sbc::SBC_Encoder_Init(&g_enc);
}

std::vector<uint8_t> SbcEncoder::EncodeFrame(const int16_t* interleavedPcm) {
    int16_t pcm[256];
    std::memcpy(pcm, interleavedPcm, sizeof(pcm));
    std::vector<uint8_t> frame(FRAME_BYTES, 0);
    g_enc.ps16PcmBuffer = pcm;
    g_enc.pu8Packet = frame.data();
    g_enc.u8NumPacketToEncode = 1;
    ds_sbc::SBC_Encoder(&g_enc);            // заголовок, CRC-8, распределение бит, упаковка
    return frame;
}
