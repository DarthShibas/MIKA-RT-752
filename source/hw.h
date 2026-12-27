/* MIKA for the Radtel RT-752: the hardware. Copyright 2026 The MIKA Project. Apache License 2.0, see LICENSE.
 * PY32F07x (Cortex-M0+, 128 KB flash, 16 KB RAM, 24 MHz), BK4829 radio, ST7735S 160x128, SPI flash. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32;
#define R32(a) (*(volatile u32 *)(a))
#define PA 0x50000000u
#define PB 0x50000400u
#define PC 0x50000800u
#define PF 0x50001400u
#define HI_(p, n) (R32((p) + 0x18) = 1u << (n))
#define LO_(p, n) (R32((p) + 0x28) = 1u << (n))
#define IN_(p, n) (R32((p) + 0x10) >> (n) & 1)
#define HI(...) HI_(__VA_ARGS__)
#define LO(...) LO_(__VA_ARGS__)
#define IN(...) IN_(__VA_ARGS__)
/* pins */
#define LED_TX PA, 13	/* low = on */
#define LED_RX PA, 14
#define LIGHT PA, 15
#define SF_CS PB, 6
#define LCD_CS PB, 2
#define LCD_DC PB, 10
#define LCD_RST PB, 11
#define VHF_PA PB, 7
#define RF_CS PB, 14
#define RF_CK PB, 12
#define RF_DA PB, 13
#define AMP PC, 15

extern volatile u32 ms;
extern volatile u8 knobUp, knobDn;
void hwInit(void);
void wait(u32 n);
void feed(void);
u16 rfRead(u8 r);
void rfWrite(u8 r, u16 v);
bool fmWrite(u8 r, u16 v);
u16 fmRead(u8 r);
void sfRead(u32 a, void *p, u32 n);
void sfErase(u32 a);
void sfWrite(u32 a, const void *p, u32 n);
void lcdInit(void);
void lcdWin(int x, int y, int w, int h);
/* Every byte out is matched by reading one back. The SPI has buffers: unread bytes would make the next command
 * look finished while it is still being sent. */
static inline void spiOut(u8 b)
{
	R32(0x4001300C) = b;
	while (!(R32(0x40013008) & 1)) ;
	(void)R32(0x4001300C);
}
static inline void lcdPx(u16 c) { spiOut(c >> 8); spiOut(c); }
void lcdEnd(void);
u16 adc(int ch);
int keyScan(void);
extern volatile u8 keyQ[16], keyW, keyNow, lightDuty;
void toneOut(u32 hz);
void reboot(void);
typedef int16_t s16;
#define ASEC 4064	/* bytes of sound in a flash sector, behind 32 that describe it */
extern u8 *aBuf;
extern volatile u16 aIn, aOut, aPeak;
extern volatile u8 aMode, aMarks;
extern volatile s32 aGain;
extern s32 aVal, aIdx;
extern struct Mark { s16 val; u8 idx; } aMark[2];
void audioStart(int mode);
void audioStop(void);
void uartTx(u8 b);
extern u8 rxb[16], *rxp;	/* where the cable's bytes go, and how many fit */
extern volatile u16 rxMax;
extern volatile u16 rxn;
extern volatile u32 rxt;
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
enum { K0, K1, K2, K3, K4, K5, K6, K7, K8, K9, KUP, KDOWN, KMENU, KEXIT, KSTAR, KHASH, KAB, KX, KS1, KS2, KPTT, KNONE = 255 };
