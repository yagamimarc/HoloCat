#pragma once
#include <stdint.h>

#ifndef PRISM_MIRROR_MODE
#define PRISM_MIRROR_MODE 4
#endif
#ifndef LDR_INVERTED
#define LDR_INVERTED 1
#endif
#ifndef HOLO_USE_DMA
#define HOLO_USE_DMA 1
#endif
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef HOLO_WIFI_SSID
#define HOLO_WIFI_SSID ""
#endif
#ifndef HOLO_WIFI_PASSWORD
#define HOLO_WIFI_PASSWORD ""
#endif

#ifndef WIFI_SSID
#define WIFI_SSID HOLO_WIFI_SSID
#endif
#ifndef WIFI_PASS
#define WIFI_PASS HOLO_WIFI_PASSWORD
#endif
#ifndef HOLO_LDR_ENABLED
#define HOLO_LDR_ENABLED 1
#endif

#if !defined(USER_SETUP_LOADED) || !defined(ILI9341_DRIVER) || defined(ST7789_DRIVER) || defined(TFT_INVERSION_ON) || defined(TFT_INVERSION_OFF) || defined(USE_HSPI_PORT) || defined(USE_FSPI_PORT)
#error Unexpected CYD driver, inversion override or SPI host
#endif
namespace cfg {
// GPIO34 at 0 dB. Idle noise near 0..19; sustained cover reached 382.
constexpr int ldrLow=20, ldrHigh=220;
static_assert(ldrLow>=0 && ldrHigh<=4095 && ldrHigh-ldrLow>=64,"LDR contrast");
constexpr int ldr=34, red=4, green=16, blue=17, sda=27, scl=22, tap=32, backlight=TFT_BL;
constexpr int pins[]={TFT_MISO,TFT_MOSI,TFT_SCLK,TFT_CS,TFT_DC,backlight,TOUCH_CS,
                      BOOT_KEY_PIN,tap,ldr,red,green,blue,sda,scl};
constexpr unsigned count=sizeof(pins)/sizeof(*pins);
constexpr bool unique(unsigned i=0,unsigned j=1) {
  return i>=count ? true : j>=count ? unique(i+1,i+2) : pins[i]!=pins[j] && unique(i,j+1);
}
static_assert(unique(),"Duplicate GPIO");
static_assert(TFT_WIDTH==240 && TFT_HEIGHT==320 && TFT_MISO==12 && TFT_MOSI==13 &&
 TFT_SCLK==14 && TFT_CS==15 && TFT_DC==2 && TFT_RST==-1 && TFT_BL==21 &&
 TOUCH_CS==33 && BOOT_KEY_PIN==0 && SPI_FREQUENCY==40000000 &&
 SPI_READ_FREQUENCY==20000000 && SPI_TOUCH_FREQUENCY==2500000,"CYD wiring mismatch");
constexpr int side=200, rows=8, colors=256;
struct Orientation { uint8_t madctl, x, y; };
constexpr Orientation modes[]={
 {0x08,20,60},{0x48,20,60},{0x88,20,60},{0xC8,20,60},
 {0x28,60,20},{0x68,60,20},{0xA8,60,20},{0xE8,60,20}
};
constexpr bool valid(unsigned i=0) {
 return i==8 ? true :
 (modes[i].madctl==(0x08 | ((i&3)<<6) | (i>=4?0x20:0)) &&
 side+2*modes[i].x==(i>=4?320:240) && side+2*modes[i].y==(i>=4?240:320) && valid(i+1));
}
static_assert(PRISM_MIRROR_MODE>=0 && PRISM_MIRROR_MODE<8 && valid(),"Invalid prism geometry");
static_assert(side%rows==0 && (HOLO_USE_DMA==0 || HOLO_USE_DMA==1),"DMA config");
constexpr uint16_t spi565(uint16_t c) { return uint16_t((c<<8)|(c>>8)); }
static_assert(spi565(0xf800)==0x00f8 && spi565(0x07e0)==0xe007 && spi565(0x001f)==0x1f00,"Wire order");
constexpr uint32_t baud=115200, frameMs=33, sensorMs=100, wireTimeoutMs=20;
constexpr int renderCore=1, renderPriority=2, logicCore=0, logicPriority=1;
constexpr uint32_t ntpTimeoutMs=10000, ntpPeriodMs=8UL*3600000, sleepMs=120000, wakeMs=60000;
constexpr float hotIn=29, hotOut=27.5f, coldIn=14, coldOut=15.5f, stormIn=-3, stormOut=-1.5f;
constexpr float sleepLux=.20f, wakeLux=.35f, shakeG=1.8f, tiltDeg=25;
static_assert(hotIn>hotOut && coldIn<coldOut && stormIn<stormOut && sleepLux<wakeLux,"Hysteresis");
}
