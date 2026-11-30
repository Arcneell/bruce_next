
// #ifndef __LORA_MENU_H__
// #define __LORA_MENU_H__
#ifndef __LORA_RF_H__
#define __LORA_RF_H__
#if !defined(LITE_VERSION)
#include "HWCDC.h"
void lorachat();
void loraconf();
// Makes the SX1262 the selected radio (in memory; the LoRa app menu can still change it).
void setLoraRadioVariantSX1262();
#endif
#endif
