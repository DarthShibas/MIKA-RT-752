/* MIKA for the Radtel RT-752: the hardware. Copyright 2026 The MIKA Project. Apache License 2.0, see LICENSE. */
#include "hw.h"
#define RCC 0x40021000u
#define SPI1 0x40013000u
#define USART1 0x40013800u
#define ADC1 0x40012400u
#define TIM1 0x40012C00u
#define IWDG 0x40003000u
extern u32 _sdata, _edata, _sidata, _sbss, _ebss, _estack;
int main(void);
volatile u32 ms;
u8 rxb[16], *rxp = rxb;
volatile u16 rxMax = sizeof rxb;
volatile u16 rxn;
volatile u32 rxt;

/* ---- pins: mode (0 in, 1 out, 2 function, 3 analog), pull (0, 1 up, 2 down), level, function ---- */
#define P(m, pull, od, af) ((m) | (pull) << 2 | (od) << 4 | (af) << 5)
#define I P(0, 1, 1, 0)
#define O1 P(1, 1, 1, 0)
#define O0 P(1, 1, 0, 0)
static const u16 pins[4][16] = {
	{ O1, O1, O1, O1, I, I, I, I, P(2, 2, 0, 2), P(2, 1, 0, 1), P(2, 1, 0, 1), O1, I, O1, O1, O0 },
	{ 3, 3, O1, P(2, 2, 0, 0), P(2, 1, 0, 0), P(2, 1, 0, 0), O1, O0, O0, O0, O1, O1, O0, O0, O1, O1 },
	{ I, I, I, I, I, I, I, I, I, I, I, I, I, I, I, O0 },
	{ I, I, I, I, I, O0, O0, I, I, I, I, I, I, I, I, I },
};
static const u32 ports[4] = { PA, PB, PC, PF };

static void pinInit(void)
{
	R32(RCC + 0x34) |= 0x27;
	for (int p = 0; p < 4; p++) {
		u32 mode = 0, pull = 0, od = 0, a0 = 0, a1 = 0;
		for (int i = 0; i < 16; i++) {
			u16 v = pins[p][i];
			mode |= (v & 3u) << (2 * i);
			pull |= (v >> 2 & 3u) << (2 * i);
			od |= (v >> 4 & 1u) << i;
			if (i < 8) a0 |= (u32)(v >> 5) << (4 * i); else a1 |= (u32)(v >> 5) << (4 * i - 32);
		}
		R32(ports[p] + 0x14) = od;	/* levels first, so nothing glitches on */
		R32(ports[p] + 0x20) = a0;
		R32(ports[p] + 0x24) = a1;
		R32(ports[p] + 0x0C) = pull;
		R32(ports[p] + 0x08) = 0x55555555;
		R32(ports[p]) = mode;
	}
}

void feed(void) { R32(IWDG) = 0xAAAA; }

void wait(u32 n)
{
	u32 t = ms;
	while (ms - t < n) feed();
}

static void us(u32 n) { for (n *= 5; n; n--) __asm volatile("nop"); }

void hwInit(void)
{
	pinInit();
	R32(RCC + 0x40) |= 1 << 9 | 1 << 11 | 1 << 12 | 1 << 14;	/* ADC, TIM1, SPI1, USART1 */
	R32(SPI1) = 0x4044;
	R32(USART1 + 8) = 0xD0;	/* 115200 */
	R32(USART1 + 12) = 0x202C;
	R32(ADC1 + 8) = 1;
	R32(ADC1 + 0x14) = 0x24000000;
	R32(TIM1 + 0x18) = 0x68;
	R32(TIM1 + 0x44) = 0x8000;
	R32(TIM1 + 0x28) = 23;	/* 1 MHz */
	R32(0xE000E014) = 6000 - 1;	/* 4 kHz: four ticks are a millisecond */
	R32(0xE000E018) = 0;
	R32(0xE000E010) = 7;
	R32(0xE000E100) = 1u << 27;
	R32(0xE000ED20) = 3u << 30;	/* the clock interrupt, with its look at the keys, gives way to the sound */
	__asm volatile("cpsie i");
	R32(IWDG) = 0x5555;
	R32(IWDG + 4) = 3;	/* 32 kHz / 32 */
	R32(IWDG + 8) = 2000;	/* about 2 s */
	R32(IWDG) = 0xCCCC;
}

/* ---- FM broadcast chip: RDA5807 ----
 * I2C on PB9 (data) and PB12 (clock). The clock wire is shared with the radio chip, which doesn't listen while its select
 * line is high; between transfers both wires stay low, as in the factory's firmware. */
#define FM_DA PB, 9
#define FM_CK PB, 12
static void i2cBit(bool b) { if (b) HI(FM_DA); else LO(FM_DA); us(1); HI(FM_CK); us(2); LO(FM_CK); us(1); }
static bool i2cIn(void)
{
	R32(PB) &= ~(3u << 18);	/* input, with its pull-up */
	us(2);
	HI(FM_CK);
	us(2);
	bool b = IN(FM_DA);
	LO(FM_CK);
	us(1);
	LO(FM_DA);
	R32(PB) |= 1u << 18;
	return b;
}
static bool i2cOut(u8 b) { for (int i = 7; i >= 0; i--) i2cBit(b >> i & 1); return !i2cIn(); }	/* true: the chip answered */
static void i2cStart(void) { HI(FM_DA); us(1); HI(FM_CK); us(2); LO(FM_DA); us(2); LO(FM_CK); us(1); }
static void i2cStop(void) { LO(FM_DA); us(1); HI(FM_CK); us(2); HI(FM_DA); us(2); LO(FM_CK); us(1); LO(FM_DA); }
bool fmWrite(u8 r, u16 v)
{
	i2cStart();
	bool ok = i2cOut(0x22) && i2cOut(r) && i2cOut(v >> 8) && i2cOut(v);
	i2cStop();
	return ok;
}
u16 fmRead(u8 r)	/* 0 without an answer */
{
	u16 v = 0;
	i2cStart();
	bool ok = i2cOut(0x22) && i2cOut(r);
	if (ok) { i2cStart(); ok = i2cOut(0x23); }
	if (ok) {
		for (int i = 0; i < 8; i++) v = v << 1 | i2cIn();
		i2cBit(0);
		for (int i = 0; i < 8; i++) v = v << 1 | i2cIn();
		i2cBit(1);
	}
	i2cStop();
	return v;
}

/* ---- radio chip: 3 wires ---- */
static void rfByte(u32 v, int n)
{
	while (n--) {
		if (v >> n & 1) HI(RF_DA); else LO(RF_DA);
		HI(RF_CK);
		__asm volatile("nop\nnop\nnop\nnop");
		LO(RF_CK);
		__asm volatile("nop\nnop");
	}
}
void rfWrite(u8 r, u16 v)
{
	LO(RF_CS);
	rfByte(r, 8);
	rfByte(v, 16);
	HI(RF_CS);
}
u16 rfRead(u8 r)
{
	u16 v = 0;
	LO(RF_CS);
	rfByte(r | 0x80, 8);
	R32(PB) &= ~(3u << 26);
	us(1);
	for (int i = 0; i < 16; i++) {
		HI(RF_CK);
		us(1);
		v = v << 1 | IN(RF_DA);
		LO(RF_CK);
		__asm volatile("nop\nnop");
	}
	HI(RF_CS);
	R32(PB) = (R32(PB) & ~(3u << 26)) | 1u << 26;
	return v;
}

/* ---- SPI: flash memory and display ---- */
static u8 spi(u8 b)
{
	R32(SPI1 + 12) = b;
	while (!(R32(SPI1 + 8) & 1)) ;
	return R32(SPI1 + 12);
}
static void sfAddr(u8 c, u32 a) { LO(SF_CS); spi(c); spi(a >> 16); spi(a >> 8); spi(a); }
static void sfOp(u8 c) { LO(SF_CS); spi(c); HI(SF_CS); }
static void sfWait(void)
{
	u32 t = ms;
	LO(SF_CS);
	spi(5);
	while ((spi(255) & 1) && ms - t < 1000) feed();
	HI(SF_CS);
}
void sfRead(u32 a, void *p, u32 n)
{
	u8 *d = p;
	sfAddr(3, a);
	while (n--) *d++ = spi(255);
	HI(SF_CS);
}
/* The factory calibration is at 0x2200: nothing below 0x4000 is ever erased here, except the update flag in sector 0 */
void sfErase(u32 a)
{
	if (a >= 0x1000 && a < 0x4000) return;
	sfOp(6);
	sfAddr(0x20, a);
	HI(SF_CS);
	sfWait();
}
void sfWrite(u32 a, const void *p, u32 n)
{
	const u8 *s = p;
	if (a >= 0x1000 && a < 0x4000) return;
	while (n) {
		u32 k = 256 - (a & 255);
		if (k > n) k = n;
		sfOp(6);
		sfAddr(2, a);
		for (u32 i = 0; i < k; i++) spi(*s++);
		HI(SF_CS);
		sfWait();
		a += k; n -= k;
	}
}

static void lcdCmd(u8 c) { LO(LCD_CS); LO(LCD_DC); spi(c); HI(LCD_DC); }
void lcdInit(void)
{
	static const u8 seq[] = {	/* command, count, data */
		0xB1, 3, 5, 0x3A, 0x3A, 0xB2, 3, 5, 0x3A, 0x3A, 0xB3, 6, 5, 0x3A, 0x3A, 5, 0x3A, 0x3A, 0xB4, 1, 3,
		0xC0, 3, 0x44, 4, 4, 0xC1, 1, 0xC0, 0xC2, 2, 0x0D, 0, 0xC3, 2, 0x8D, 0x6A, 0xC4, 2, 0x8D, 0xEE, 0xC5, 1, 0x15,
		0xE0, 16, 0x1C, 0x27, 0x11, 0x15, 0x25, 0x1E, 0x19, 0x1F, 0x20, 0x20, 0x2A, 0x39, 0, 0x1C, 0, 0x10,
		0xE1, 16, 0x10, 0x24, 0x10, 0x17, 0x28, 0x22, 0x1D, 0x22, 0x23, 0x23, 0x2D, 0x3B, 0, 0x1F, 7, 0x10,
		0x35, 1, 0, 0x3A, 1, 5, 0x36, 1, 0x60 };
	HI(LCD_RST); wait(2); LO(LCD_RST); wait(50); HI(LCD_RST); wait(120);
	lcdCmd(0x11); HI(LCD_CS); wait(120);
	for (u32 i = 0; i < sizeof seq;) {
		lcdCmd(seq[i++]);
		for (int n = seq[i++]; n; n--) spi(seq[i++]);
		HI(LCD_CS);
	}
	lcdCmd(0x29); HI(LCD_CS);
}
void lcdWin(int x, int y, int w, int h)
{
	lcdCmd(0x2A); spi(0); spi(x); spi(0); spi(x + w - 1);
	lcdCmd(0x2B); spi(0); spi(y); spi(0); spi(y + h - 1);
	lcdCmd(0x2C);
}
void lcdEnd(void) { HI(LCD_CS); }

u16 adc(int ch)
{
	u32 t = ms;
	R32(ADC1) &= ~2u;
	R32(ADC1 + 0x38) = ch;
	R32(ADC1 + 8) |= 0x5E0000;	/* start; the E chooses software as the trigger, without it nothing is measured */
	while (!(R32(ADC1) & 2) && ms - t < 5) ;
	return R32(ADC1 + 0x50) & 0xFFF;
}

/* ---- keys ---- */
int keyScan(void)
{
	static const u8 col[5] = { 0, 1, 2, 3, 11 };
	/* the pad is UP, DOWN, LEFT (= DOWN) and RIGHT (= UP); KX and KAB are the yellow keys left and right of it */
	static const u8 map[20] = { K4, K5, K6, K0, K1, K2, K3, KSTAR, KX, KDOWN, KUP, KAB, KMENU, KDOWN, KUP, KEXIT, K7, K8, K9, KHASH };
	for (int c = 0; c < 5; c++) HI(PA, col[c]);
	us(4);
	if (!IN(PA, 6)) return KPTT;	/* these three have wires of their own */
	if (!IN(PA, 7)) return KS1;
	if (!IN(PA, 5)) return KS2;
	for (int c = 0; c < 5; c++) {
		LO(PA, col[c]);
		us(5);
		u32 v = R32(PA + 0x10) >> 4 & 15;
		HI(PA, col[c]);
		us(3);
		for (int r = 0; r < 4; r++)
			if (!(v >> r & 1)) return !IN(PA, 6) ? KPTT : map[c * 4 + r];
	}
	return KNONE;
}

/* square tone on the audio PWM pin; 0 = off */
void toneOut(u32 hz)
{
	if (hz) {
		u32 n = 1000000 / hz;
		R32(TIM1 + 0x2C) = n - 1;
		R32(TIM1 + 0x34) = n / 12;
		R32(TIM1 + 0x14) = 1;
		R32(TIM1 + 0x20) = 1;
		R32(TIM1) = 0x81;
	} else {
		R32(TIM1 + 0x34) = 0;
		R32(TIM1 + 0x20) = 0;
		R32(TIM1) = 0x80;
	}
}

void uartTx(u8 b)
{
	R32(USART1 + 4) = b;
	while (!(R32(USART1) & 0x40)) ;
}

/* ---- recording and playing: 8000 samples a second, 4 bits each (IMA ADPCM) ----
 * The received audio is on PB1, analog input 9. Sound goes out as the pulse width on the pin that also makes the beeps.
 * The timer runs at 16 kHz: recording averages two measurements, playing puts a step between two samples. */
#define TIM16 0x40014400u
u8 *aBuf;	/* a ring of 4096 bytes: what was recorded, or what is to be played */
volatile u16 aIn, aOut, aPeak;
volatile u8 aMode;	/* 0 off, 1 recording, 2 playing, 3 recording, but paused */
volatile s32 aGain;	/* 64 = 1 */
s32 aVal, aIdx;
struct Mark aMark[2];	/* where the coder was at the beginning of a flash sector */
volatile u8 aMarks;
static s32 aDc, aSum, aG;
static u16 aLeft;
static u8 aHalf, aByte;
static bool second;	/* half of a byte */
static const u16 imaStep[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
	253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
	5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
static const signed char imaNext[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
static void imaMove(u32 c)
{
	s32 st = imaStep[aIdx], d = st >> 3;
	if (c & 4) d += st;
	if (c & 2) d += st >> 1;
	if (c & 1) d += st >> 2;
	aVal += c & 8 ? -d : d;
	if (aVal > 32767) aVal = 32767;
	if (aVal < -32768) aVal = -32768;
	aIdx += imaNext[c & 7];
	if (aIdx < 0) aIdx = 0;
	if (aIdx > 88) aIdx = 88;
}
static u32 imaCode(s32 v)
{
	s32 st = imaStep[aIdx], d = v - aVal;
	u32 c = 0;
	if (d < 0) { c = 8; d = -d; }
	if (d >= st) { c |= 4; d -= st; }
	if (d >= st >> 1) { c |= 2; d -= st >> 1; }
	if (d >= st >> 2) c |= 1;
	imaMove(c);
	return c;
}
static void audio(void)
{
	R32(TIM16 + 0x10) = 0;
	aHalf ^= 1;
	if (aMode & 1) {
		s32 x = R32(ADC1 + 0x50) & 0xFFF;
		R32(ADC1 + 8) |= 0x5E0000;	/* the next one */
		if (aHalf) { aSum = x; return; }
		x += aSum;
		aDc += ((x << 8) - aDc) >> 10;
		if (aMode != 1) return;
		x -= aDc >> 8;
		s32 a = x < 0 ? -x : x;
		if (a > aPeak) aPeak = a;
		aG += (aGain - aG) >> 5;
		x = x * aG >> 6;
		if (x > 32000) x = 32000;
		if (x < -32000) x = -32000;
		if (!second && !aLeft) { aMark[aMarks & 1].val = aVal; aMark[aMarks & 1].idx = aIdx; aMarks++; aLeft = ASEC; }
		u32 c = imaCode(x);
		if (!second) aByte = c;
		else {
			if ((u16)(aIn - aOut) < 4096) aBuf[aIn & 4095] = aByte | c << 4;
			aIn++;
			aLeft--;
		}
		second = !second;
	} else {
		static s32 was;
		if (aHalf) { R32(TIM1 + 0x34) = 128 + ((was + aVal) >> 9); return; }
		R32(TIM1 + 0x34) = 128 + (aVal >> 8);
		was = aVal;
		if (aOut == aIn) { aVal -= aVal >> 4; return; }	/* nothing there: fade out */
		imaMove(second ? aByte >> 4 : (aByte = aBuf[aOut & 4095]) & 15);
		if (second) aOut++;
		second = !second;
	}
}
/* 1: record. 2: play; aVal, aIdx and the first aIn bytes are there already */
void audioStart(int mode)
{
	aOut = aMarks = aLeft = 0;
	second = false;
	aPeak = 0;
	aG = aGain = 256;
	if (mode == 1) {
		R32(ADC1) &= ~2u;
		R32(ADC1 + 0x38) = 9;
		aDc = 4096 << 8;
		aVal = aIdx = aIn = 0;
	} else {
		R32(TIM1) = 0x80;
		R32(TIM1 + 0x28) = 0;
		R32(TIM1 + 0x2C) = 255;
		R32(TIM1 + 0x34) = 128;
		R32(TIM1 + 0x14) = 1;
		R32(TIM1 + 0x20) = 1;
		R32(TIM1) = 0x81;
	}
	aMode = mode;
	R32(RCC + 0x40) |= 1u << 17;
	R32(TIM16 + 0x28) = 0;
	R32(TIM16 + 0x2C) = 1499;
	R32(TIM16 + 0x0C) = 1;
	R32(0xE000E100) = 1u << 21;
	R32(TIM16) = 1;
}
void audioStop(void)
{
	R32(TIM16) = 0;
	R32(TIM16 + 0x10) = 0;
	R32(0xE000E180) = 1u << 21;
	if (aMode == 2) { toneOut(0); R32(TIM1 + 0x28) = 23; }	/* as the beeps need it */
	aMode = 0;
}

/* Transmitter off with a few direct writes: works from any state */
static void txKill(void)
{
	R32(PB) = (R32(PB) & ~(3u << 26)) | 1u << 26;
	LO(VHF_PA);
	HI(RF_CS);
	rfWrite(0x33, 0x0130);
	rfWrite(0x36, 0x00FF);
	rfWrite(0x30, 0);
}
void reboot(void)
{
	txKill();
	R32(0xE000ED0C) = 0x05FA0004;
	for (;;) ;
}
static void crash(void) { reboot(); }
volatile u8 lightDuty;	/* 0-16 */
volatile u8 keyQ[16], keyW;	/* keys as they change, seen by the clock interrupt: none is lost while drawing */
volatile u8 keyNow = KNONE;
volatile u8 knobUp, knobDn;	/* clicks, counted by the clock interrupt */
static void sysTick(void)
{
	static u8 last = KNONE, n, sub;
	if (++sub & 15) { if ((sub & 15) == lightDuty) LO(LIGHT); } else if (lightDuty) HI(LIGHT); else LO(LIGHT);	/* 250 times a second */
	if (sub & 3) return;
	ms++;
	{	/* channel knob: two contacts. It rests with both open or both closed, so one click is half a cycle */
		static u8 st = 3;
		static signed char sum;
		static const signed char q[16] = { 0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0 };
		u8 v = IN(PC, 13) << 1 | IN(PC, 14);
		if (v != st) {
			sum += q[st << 2 | v];
			st = v;
			if (v == 3 || v == 0) { if (sum >= 2) knobUp++; else if (sum <= -2) knobDn++; sum = 0; }
		}
	}
	if (ms & 7) return;
	u8 k = keyScan();
	if (k != last) { last = k; n = 0; return; }
	if (n < 3) n++;
	if (n == 2 && k != keyNow) { keyNow = k; keyQ[keyW & 15] = k; keyW++; }
}
static void usart(void)
{
	(void)R32(USART1);
	u8 b = R32(USART1 + 4);
	R32(USART1) = 0;
	if (rxn < rxMax) rxp[rxn++] = b;
	rxt = ms;
}
static void start(void)
{
	pinInit();
	txKill();	/* a watchdog restart must not leave the radio chip transmitting */
	for (u32 *d = &_sdata, *s = &_sidata; d < &_edata;) *d++ = *s++;
	for (u32 *d = &_sbss; d < &_ebss;) *d++ = 0;
	R32(0xE000ED08) = 0x08002000;
	main();
	reboot();
}
#define X crash
__attribute__((section(".isr"), used)) static void (*const vectors[48])(void) = {
	(void (*)(void))&_estack, start, crash, crash, 0, 0, 0, 0, 0, 0, 0, crash, 0, 0, crash, sysTick,
	X, X, X, X, X, X, X, X, X, X, X, X, X, X, X, X, X, X, X, X, X, audio, X, X, X, X, X, usart, X, X, X, X };

/* ---- what the compiler expects ---- */
__attribute__((used)) void *memcpy(void *d, const void *s, size_t n) { u8 *a = d; const u8 *b = s; while (n--) { *a++ = *b++; __asm volatile(""); } return d; }
__attribute__((used)) void *memset(void *d, int c, size_t n) { u8 *a = d; while (n--) { *a++ = c; __asm volatile(""); } return d; }
int memcmp(const void *a, const void *b, size_t n) { const u8 *x = a, *y = b; for (; n--; x++, y++) if (*x != *y) return *x - *y; return 0; }
uint64_t udm(u32 n, u32 d), sdm(s32 n, s32 d);	/* called by the compiler's division, see below */
__attribute__((used)) uint64_t udm(u32 n, u32 d)
{
	u32 q = 0, r = 0;
	if (!d) return 0;
	for (int i = 31; i >= 0; i--) {
		r = r << 1 | (n >> i & 1);
		if (r >= d) { r -= d; q |= 1u << i; }
	}
	return (uint64_t)r << 32 | q;
}
__attribute__((used)) uint64_t sdm(s32 n, s32 d)
{
	uint64_t v = udm(n < 0 ? -(u32)n : (u32)n, d < 0 ? -(u32)d : (u32)d);
	u32 q = v, r = v >> 32;
	if ((n < 0) != (d < 0)) q = -q;
	if (n < 0) r = -r;
	return (uint64_t)r << 32 | q;
}
__asm(".thumb\n.global __aeabi_uidivmod\n.global __aeabi_uidiv\n.global __aeabi_idivmod\n.global __aeabi_idiv\n"
	".thumb_func\n__aeabi_uidivmod:\n.thumb_func\n__aeabi_uidiv:\npush {r4,lr}\nbl udm\npop {r4,pc}\n"
	".thumb_func\n__aeabi_idivmod:\n.thumb_func\n__aeabi_idiv:\npush {r4,lr}\nbl sdm\npop {r4,pc}\n"
	".global __aeabi_memcpy\n.global __aeabi_memcpy4\n.thumb_func\n__aeabi_memcpy:\n.thumb_func\n__aeabi_memcpy4:\npush {r4,lr}\nbl memcpy\npop {r4,pc}\n"
	".global __aeabi_memclr\n.global __aeabi_memclr4\n.thumb_func\n__aeabi_memclr:\n.thumb_func\n__aeabi_memclr4:\npush {r4,lr}\nmovs r2,r1\nmovs r1,#0\nbl memset\npop {r4,pc}\n");
