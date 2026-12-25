/* MIKA for the Radtel RT-752. Copyright 2026 The MIKA Project. Apache License 2.0, see LICENSE. */
#include "hw.h"
#include "gen.h"
#include "link.h"

/* ================= settings and channels ================= */
enum { S_SQL, S_STEP, S_DUAL, S_THEME, S_LIGHT, S_BEEP, S_TOT, S_BUSY, S_SK1, S_SK2, S_SHOW, S_TAIL, S_N };
typedef struct {	/* 24 bytes; frequencies in 10 Hz */
	u32 rx, tx;
	u16 rxt, txt;	/* 0xFFFF none, up to 2541 CTCSS in 0.1 Hz, then DCS */
	u8 wide, am, pwr, scan, ro, spare[3];	/* am: 0 automatic, 1 FM, 2 AM */
} Chan;
typedef struct {
	u32 magic;
	u16 seq;
	u8 v[S_N + 4];
	u8 mr[2], ch[2], side, spare;	/* channel mode, channel number 0-249, selected side */
	Chan vfo[2];
	u16 sum;
} Set;
static Set set;
static Chan cur[2];
static char name[2][13];
#define SETA 0x3F0000u
#define CHA(s, c) (0x8000u + (s) * 0x2000u + (c) * 32u)
static u32 setDirty;
static union { u8 sec[4096]; u8 fall[40][80]; } big;	/* one flash sector, or the waterfall */

static const u32 steps[] = { 250, 500, 625, 833, 1000, 1250, 2500, 5000, 10000, 100000 };	/* 10 Hz */
static const u8 limits[S_N] = { 9, 9, 1, 11, 6, 1, 6, 1, 8, 8, 1, 1 };

static u16 sum16(const u8 *p, u32 n) { u16 s = 0x5AA5; while (n--) s = (u16)(s << 1 | s >> 15) + *p++; return s; }
static u32 bcd(const u8 *p)
{
	u32 v = 0;
	for (int i = 3; i >= 0; i--) {
		if (p[i] > 0x99 || (p[i] & 15) > 9) return 0;
		v = v * 100 + (p[i] >> 4) * 10 + (p[i] & 15);
	}
	return v;
}
static void toBcd(u8 *p, u32 v) { for (int i = 0; i < 4; i++) { u32 d = v % 100; v /= 100; p[i] = d / 10 << 4 | d % 10; } }

static bool chRead(int s, int c, Chan *k, char *nm)
{
	u8 b[32];
	sfRead(CHA(s, c), b, 32);
	k->rx = bcd(b);
	if (b[0] == 0xFF || k->rx < 1800000 || k->rx > 58000000) return false;
	k->tx = bcd(b + 4);
	if (!k->tx) k->tx = k->rx;
	k->rxt = b[8] | b[9] << 8;
	k->txt = b[10] | b[11] << 8;
	if (!k->rxt) k->rxt = 0xFFFF;
	if (!k->txt) k->txt = 0xFFFF;
	k->pwr = b[13] & 0x20 ? 2 : b[13] & 0x40 ? 1 : 0;
	k->wide = b[13] >> 4 & 1;
	k->scan = b[14] >> 3 & 1;
	k->ro = 0; k->am = 0;
	if ((b[19] & 0xF0) == 0xA0) { k->ro = b[19] & 1; k->am = b[19] >> 1 & 3; }	/* MIKA's own byte */
	if (k->am > 2) k->am = 0;
	if (nm) {
		int i = 0;
		for (; i < 12 && b[20 + i] >= 32 && b[20 + i] < 127; i++) nm[i] = b[20 + i];
		while (i && nm[i - 1] == ' ') i--;
		nm[i] = 0;
	}
	return true;
}
static void sfUpdate(u32 a, const void *p, u32 n)	/* change a part of a flash sector */
{
	sfRead(a & ~4095u, big.sec, 4096);
	if (!memcmp(big.sec + (a & 4095), p, n)) return;
	memcpy(big.sec + (a & 4095), p, n);
	sfErase(a & ~4095u);
	sfWrite(a & ~4095u, big.sec, 4096);
}
static void chWrite(int s, int c, const Chan *k, const char *nm)
{
	u8 b[32];
	sfRead(CHA(s, c), b, 32);
	if (b[0] == 0xFF) { memset(b, 0, 32); b[12] = 0x80; memset(b + 20, ' ', 12); }
	toBcd(b, k->rx); toBcd(b + 4, k->tx);
	b[8] = k->rxt; b[9] = k->rxt >> 8; b[10] = k->txt; b[11] = k->txt >> 8;
	b[13] = (b[13] & 0x8F) | (k->pwr == 2 ? 0x20 : k->pwr == 1 ? 0x40 : 0) | k->wide << 4;
	b[14] = (b[14] & ~8) | k->scan << 3;
	b[19] = 0xA0 | k->ro | k->am << 1;
	if (nm) { memset(b + 20, ' ', 12); for (int i = 0; i < 12 && nm[i]; i++) b[20 + i] = nm[i]; }
	sfUpdate(CHA(s, c), b, 32);
}
static void chErase(int s, int c) { u8 b[32]; memset(b, 0xFF, 32); sfUpdate(CHA(s, c), b, 32); }

static void setSave(void)
{
	set.seq++;
	set.sum = sum16((u8 *)&set, offsetof(Set, sum));
	u32 a = SETA + (set.seq & 1) * 0x1000;	/* two copies, in turn */
	sfErase(a);
	sfWrite(a, &set, sizeof set);
	setDirty = 0;
}
static void touchSet(void) { setDirty = ms | 1; }
static void setLoad(void)
{
	Set t;
	bool ok = false;
	for (int i = 0; i < 2; i++) {
		sfRead(SETA + i * 0x1000, &t, sizeof t);
		if (t.magic == 0x4D4B3735 && t.sum == sum16((u8 *)&t, offsetof(Set, sum)) && (!ok || (int16_t)(t.seq - set.seq) > 0)) { set = t; ok = true; }
	}
	if (!ok) {
		static const u8 def[S_N] = { 3, 5, 1, 0, 3, 1, 4, 0, 1, 2, 0, 1 };
		memset(&set, 0, sizeof set);
		set.magic = 0x4D4B3735;
		memcpy(set.v, def, S_N);
		set.vfo[0] = (Chan){ 14652000, 14652000, 0xFFFF, 0xFFFF, 1, 0, 0, 1, 0, { 0 } };
		set.spare = 1;	/* new: begin with the first channels */
		set.vfo[1] = (Chan){ 44600000, 44600000, 0xFFFF, 0xFFFF, 1, 0, 0, 1, 0, { 0 } };
	}
	for (int i = 0; i < S_N; i++) if (set.v[i] > limits[i]) set.v[i] = 0;
	for (int s = 0; s < 2; s++) {
		set.mr[s] &= 1;
		if (set.ch[s] > 249) set.ch[s] = 0;
		if (set.vfo[s].rx < 1800000 || set.vfo[s].rx > 58000000) set.vfo[s].rx = set.vfo[s].tx = 14652000;
	}
	set.side &= 1;
}

/* ================= radio ================= */
static u8 act;			/* side the radio is on now */
static bool txOn, rxOpen, audio, monitor, scanning, amNow;
static u16 gpioRf, rssi, micLevel;
static u8 pwrCal[3];
static u32 txStart, busyAt, scanAt, dualAt;
static const char *note;
static u32 noteAt;
static bool redraw;

static void say(const char *s) { note = s; noteAt = ms; redraw = true; }
static void rfPins(u16 v) { if (v != gpioRf) { gpioRf = v; rfWrite(0x33, 0x100 | v); } }
static bool isAm(const Chan *k) { return k->am == 2 || (!k->am && k->rx >= 10800000 && k->rx < 13700000); }
static bool ham(u32 f) { return (f >= 14400000 && f <= 14800000) || (f >= 42000000 && f <= 45000000); }

/* Why this can't transmit, or 0. The VFO stays inside the US amateur bands; a programmed channel may use the
 * ranges the power stages are made for. */
static const char *txStop(int s)
{
	const Chan *k = &cur[s];
	if (k->ro) return "Receive only";
	if (isAm(k)) return "No TX in AM";
	if (k->tx >= 16237500 && k->tx <= 16257500) return "Weather: RX only";
	if (!ham(k->tx) && (!set.mr[s] || !((k->tx >= 13600000 && k->tx < 17400000) || (k->tx >= 40000000 && k->tx < 48000000)))) return "Outside TX band";
	return 0;
}

static u32 golay(u32 c)	/* 23-bit DCS word of a code of 9 bits */
{
	u32 w = c | 0x800, x = w;
	for (int i = 0; i < 12; i++) { x <<= 1; if (x & 0x1000) x ^= 0x8EA; }
	return w | (x & 0xFFE) << 11;
}
static bool isDcs(u16 t) { return t > 2541 && t != 0xFFFF; }
static void rfTone(u16 t)
{
	if (t == 0xFFFF) { rfWrite(0x51, 0x303B); return; }
	if (!isDcs(t)) {
		rfWrite(0x51, 0xB03B);
		rfWrite(0x07, (u32)t * 20649 / 10000	/* chip units */);
	} else {
		u32 g = golay(t & 0x1FF);
		if (t & 0x8000) g ^= 0x7FFFFF;
		rfWrite(0x51, 0xA03B);
		rfWrite(0x07, 0x4AD7);
		rfWrite(0x08, g & 0xFFF);
		rfWrite(0x08, 0x8000 | (g >> 12 & 0xFFF));
	}
}
static void rfInit(void)
{
	static const u16 r[][2] = { { 0x37, 0x9D1F }, { 0x12, 0x03DB }, { 0x11, 0x033A }, { 0x10, 0x0318 }, { 0x14, 0x0210 }, { 0x1C, 0x07C0 }, { 0x1D, 0xE555 },
		{ 0x49, 0x2AB2 }, { 0x7B, 0x73DC }, { 0x7D, 0xE920 }, { 0x1E, 0x4C58 }, { 0x1F, 0x865A }, { 0x3E, 0x94C6 }, { 0x3A, 0x9A7C },
		{ 0x4D, 0xA004 }, { 0x53, 0x2028 }, { 0x7E, 0x303E }, { 0x40, 0x34F0 }, { 0x77, 0x88EF }, { 0x4F, 0x3F3E }, { 0x19, 0x1041 },
		{ 0x25, 0xC1BA }, { 0x28, 0x0B40 }, { 0x29, 0xAA00 }, { 0x2A, 0x6600 }, { 0x2C, 0x0022 }, { 0x2F, 0x9890 }, { 0x46, 0x6050 },
		{ 0x4A, 0x5430 }, { 0x73, 0x4691 }, { 0x35, 0x0900 }, { 0x5A, 0xC4D7 }, { 0x32, 0x0244 }, { 0x51, 0 }, { 0x52, 0x128F }, { 0x30, 0 },
		{ 0x48, 0xB3BA }, { 0x7D, 0xE910 }, { 0x40, 0x34CD }, { 0x7A, 0x589A }, { 0x4D, 0xA013 }, { 0x4E, 0x0C10 },
		{ 0x44, 0x8F88 }, { 0x45, 0x3201 }, { 0x74, 0xFA02 }, { 0x54, 0x9009 }, { 0x55, 0x31A9 }, { 0x75, 0xF50B }, { 0x47, 0x6042 } };
	rfWrite(0, 0x8000);
	rfWrite(0, 0);
	gpioRf = 0xFFFF;
	rfPins(0x30);
	rfWrite(0x36, 0x00FF);
	for (u32 i = 0; i < sizeof r / 4; i++) rfWrite(r[i][0], r[i][1]);
	/* the factory's transmit power: three levels of 67 values; the middle one of each, never more than the factory's 220 */
	static const u8 def[3] = { 0x64, 0xA0, 0xDC };
	for (int l = 0; l < 3; l++) {
		u8 b[67];
		sfRead(0x2200 + 1 + 67 * (2 - l), b, 67);
		for (int i = 1; i < 67; i++) for (int j = i; j && b[j] < b[j - 1]; j--) { u8 t = b[j]; b[j] = b[j - 1]; b[j - 1] = t; }
		u8 v = b[33];
		pwrCal[l] = v < 20 || v > 220 ? def[l] : v;
	}
}
static void rfFreq(u32 f) { rfWrite(0x38, f); rfWrite(0x39, f >> 16); }
static void mute(void) { LO(AMP); rfWrite(0x47, 0x6042); audio = false; HI(LED_RX); }

static void rfRx(int s)	/* receive on this side */
{
	static const u8 sq[10] = { 0, 1, 2, 5, 8, 30, 60, 75, 90, 105 };
	const Chan *k = &cur[s];
	act = s;
	mute();
	rxOpen = false;
	amNow = isAm(k);
	rfPins(0x3A);
	rfWrite(0x43, amNow ? (k->wide ? 0x0028 : 0x0048) : k->wide ? 0x3028 : 0x3048);
	rfWrite(0x48, k->wide ? 0xB3BA : 0xB3B7);
	rfWrite(0x4F, k->wide ? 0x2724 : 0x2D2A);
	rfWrite(0x13, amNow ? 0x03FF : 0x03DE);
	rfWrite(0x4A, amNow ? 0x5448 : 0x5430);
	rfFreq(k->rx);
	rfWrite(0x37, 0x9D1F);
	rfWrite(0x32, 0x0244);
	rfWrite(0x51, 0);
	rfWrite(0x52, 0x128F);
	rfWrite(0x30, 0);
	rfWrite(0x30, 0xBFF1);
	u32 q = 0x12 + sq[set.v[S_SQL]];
	rfWrite(0x78, (q + 2) << 8 | q);
	rfTone(amNow ? 0xFFFF : k->rxt);
	rfPins(k->rx < 30000000 ? 0x2A : 0x1A);
	busyAt = 0;
	dualAt = ms;
}
static bool rfOpen(void)	/* is there a signal for us? */
{
	const Chan *k = &cur[act];
	u16 v = rfRead(0x0C);
	if (monitor || !set.v[S_SQL]) return true;
	if (!(v & 2)) return false;
	busyAt = ms | 1;
	if (amNow || k->rxt == 0xFFFF) return true;
	if (!isDcs(k->rxt)) return v >> 10 & 1;
	return v >> 14 & 1;
}
static void loadSide(int s)
{
	name[s][0] = 0;
	if (set.mr[s] && !chRead(s, set.ch[s], &cur[s], name[s])) set.mr[s] = 0;
	if (!set.mr[s]) cur[s] = set.vfo[s];
}
static void beep(u32 hz, u32 t)
{
	if (!set.v[S_BEEP] || txOn) return;
	HI(AMP);
	toneOut(hz);
	wait(t);
	toneOut(0);
	if (!audio) LO(AMP);
}

static u32 battery(void)	/* 10 mV, averaged */
{
	static u32 avg;
	u32 v = (u32)adc(8) * 33 / 128;
	if (!avg) avg = v << 4;
	avg += v - (avg >> 4);
	return avg >> 4;
}
static u32 volts;
static int percent(void)
{
	static const u16 t[] = { 620, 690, 730, 750, 770, 800, 840 };
	static const u8 p[] = { 0, 10, 25, 45, 65, 85, 100 };
	if (volts <= t[0]) return 0;
	for (int i = 1; i < 7; i++) if (volts < t[i]) return p[i - 1] + (volts - t[i - 1]) * (p[i] - p[i - 1]) / (t[i] - t[i - 1]);
	return 100;
}

static bool txBegin(int s)
{
	const Chan *k = &cur[s];
	const char *why = txStop(s);
	if (!why && volts < 620) why = "Battery low";
	if (!why && set.v[S_BUSY] && s == act && busyAt && ms - busyAt < 300) why = "Channel busy";
	if (why) { say(why); beep(400, 120); return false; }
	mute();
	act = s;
	txOn = true;
	txStart = ms;
	bool vhf = k->tx < 30000000;
	LO(LED_TX);
	rfPins(0x3A);
	rfWrite(0x43, k->wide ? 0x3028 : 0x3048);
	rfWrite(0x13, 0x03DE);
	rfWrite(0x4A, 0x5430);
	rfFreq(k->tx);
	rfWrite(0x70, 0);
	rfWrite(0x58, 0);
	rfWrite(0x59, 0x0020);
	rfWrite(0x51, 0);
	rfWrite(0x37, 0x9D1F);
	rfWrite(0x30, 0x0200);
	rfWrite(0x30, 0xC1FE);
	rfTone(k->txt);
	rfWrite(0x50, 0xBB20);	/* microphone off until the power is up */
	if (vhf) HI(VHF_PA); else { LO(VHF_PA); rfPins(0x3E); }
	rfWrite(0x36, pwrCal[k->pwr] << 8 | 0xFF);
	wait(5);
	rfWrite(0x50, 0x3B20);
	redraw = true;
	return true;
}
static void txEnd(void)
{
	if (!txOn) return;
	const Chan *k = &cur[act];
	rfWrite(0x50, 0xBB20);
	if (k->txt != 0xFFFF && set.v[S_TAIL]) {	/* 55 Hz closes the other side's squelch quietly */
		rfWrite(0x51, 0xB03B);
		rfWrite(0x07, 0x046F);
		wait(180);
	}
	LO(VHF_PA);
	rfPins(0x3A);
	rfWrite(0x36, 0x00FF);
	rfWrite(0x30, 0);
	HI(LED_TX);
	txOn = false;
	rfRx(act);
	redraw = true;
}

/* ================= drawing ================= */
static struct { int y, h; u16 lo, hi; } bg;	/* the gradient behind text and boxes */
static const u16 *th = themes[0];
enum { T_ST = 0, T_UP = 2, T_LOW = 4, T_SEL = 6, T_ACC = 8, T_NAME, T_DIG, T_INK = 12 };
#define GREEN 0x2EC9
#define RED 0xF9C7
#define GRAY 0x8C71

static u16 night(u16 c)	/* the two night themes show one color only */
{
	int t = set.v[S_THEME];
	if (t < 10) return c;
	u32 l = ((c >> 11) * 2 * 77 + (c >> 5 & 63) * 150 + (c & 31) * 2 * 29) >> 8;	/* 0-63 */
	return t == 10 ? (l >> 1) << 11 : (l * 3 / 4) << 5;
}
static u16 mix(u16 a, u16 b, u32 n, u32 d)	/* a to b */
{
	if (!d) return b;
	u32 m = d - n;
	return ((a >> 11) * m + (b >> 11) * n) / d << 11 | ((a >> 5 & 63) * m + (b >> 5 & 63) * n) / d << 5 | ((a & 31) * m + (b & 31) * n) / d;
}
static void setBg(int y, int h, int t) { bg.y = y; bg.h = h; bg.lo = th[t]; bg.hi = th[t + 1]; }
static u16 bgAt(int y) { return mix(bg.hi, bg.lo, y - bg.y, bg.h - 1); }
static void box(int x, int y, int w, int h)	/* background */
{
	if (w <= 0) return;
	lcdWin(x, y, w, h);
	for (int j = 0; j < h; j++) { u16 c = night(bgAt(y + j)); for (int i = 0; i < w; i++) lcdPx(c); }
	lcdEnd();
	feed();
}
static void fill(int x, int y, int w, int h, u16 c)
{
	if (w <= 0) return;
	c = night(c);
	lcdWin(x, y, w, h);
	for (int i = w * h; i; i--) lcdPx(c);
	lcdEnd();
}
typedef struct { const u8 *w; const u16 *o; const u8 *d; u8 h; } Font;
static const Font FS = { fs_w, fs_o, fs_d, 11 }, FM = { fm_w, fm_o, fm_d, 15 }, FB = { fb_w, fb_o, fb_d, 19 };
static int gi(const Font *f, char c)
{
	if (f == &FB) return c >= '0' && c <= '9' ? c - '0' : c == '.' ? 10 : c == '-' ? 11 : 12;
	return c < 32 || c > 126 ? 0 : c - 32;
}
static int width(const Font *f, const char *s) { int w = 0; while (*s) w += f->w[gi(f, *s++)]; return w; }
static int text(const Font *f, int x, int y, const char *s, u16 col, u16 col2)	/* color from top to bottom */
{
	for (; *s; s++) {
		int g = gi(f, *s), w = f->w[g];
		if (x + w > 160) break;
		const u8 *d = f->d + f->o[g];
		lcdWin(x, y, w, f->h);
		for (int j = 0, k = 0; j < f->h; j++) {
			u16 b = bgAt(y + j), c = col == col2 ? col : mix(col, col2, j, f->h - 1), l[4] = { night(b), 0, 0, night(c) };
			l[1] = night(mix(b, c, 1, 3)); l[2] = night(mix(b, c, 2, 3));
			for (int i = 0; i < w; i++, k++) lcdPx(l[d[k >> 2] >> (2 * (k & 3)) & 3]);
		}
		lcdEnd();
		x += w;
	}
	return x;
}
/* text in a fixed field: clears the rest of it. right: aligned to the right end */
static void field(const Font *f, int x, int y, int w, const char *s, u16 c, bool right)
{
	int n = width(f, s);
	if (n > w) n = w;
	if (right) { box(x, y, w - n, f->h); text(f, x + w - n, y, s, c, c); }
	else { int e = text(f, x, y, s, c, c); box(e, y, x + w - e, f->h); }
}

static char *num(char *p, u32 v, int digits)
{
	char t[11];
	int n = 0;
	do { t[n++] = '0' + v % 10; v /= 10; } while (v || n < digits);
	while (n) *p++ = t[--n];
	*p = 0;
	return p;
}
static char *str(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *freq(char *p, u32 f, int dec)	/* 10 Hz units; 3 to 5 decimals */
{
	p = num(p, f / 100000, 3);
	*p++ = '.';
	f %= 100000;
	return num(p, dec == 3 ? f / 100 : dec == 4 ? f / 10 : f, dec);
}
static void toneStr(char *p, u16 t)
{
	if (t == 0xFFFF) { str(p, "Off"); return; }
	if (!isDcs(t)) { p = num(p, t / 10, 1); *p++ = '.'; num(p, t % 10, 1); return; }
	*p++ = 'D';
	*p++ = '0' + (t >> 6 & 7); *p++ = '0' + (t >> 3 & 7); *p++ = '0' + (t & 7);
	*p++ = t & 0x8000 ? 'I' : 'N';
	*p = 0;
}

/* ================= main screen ================= */
static char typed[8];
static u8 typedN;
static u32 typedAt;
static bool locked;
#define CARD(s) (14 + (s) * 57)

static void drawStatus(void)
{
	char b[24], *p;
	setBg(0, 14, T_ST);
	box(0, 0, 160, 14);
	u16 ink = th[T_INK];
	p = str(b, txOn ? "TX" : monitor ? "MON" : scanning ? "SCAN" : set.v[S_DUAL] ? "DUAL" : "RX");
	int x = text(&FS, 4, 2, b, txOn ? RED : th[T_ACC], txOn ? RED : th[T_ACC]) + 5;
	p = str(b, "SQ");
	num(p, set.v[S_SQL], 1);
	x = text(&FS, x, 2, b, ink, ink) + 5;
	if (locked) text(&FS, x, 2, "LOCK", ink, ink);
	int pc = percent();
	p = num(b, volts / 100, 1); *p++ = '.'; p = num(p, volts / 10 % 10, 1); p = str(p, "V ");
	p = num(p, pc, 1); str(p, "%");
	text(&FS, 136 - width(&FS, b), 2, b, ink, ink);
	u16 c = pc > 25 ? GREEN : RED;
	fill(139, 3, 16, 8, ink);
	box(140, 4, 14, 6);
	fill(155, 5, 2, 4, ink);
	fill(141, 5, 12 * pc / 100, 4, c);
}
static void drawMeter(int s)
{
	static u8 last[2] = { 255, 255 };
	int y = CARD(s) + 45, n = 0;
	u16 c = GREEN;
	setBg(CARD(s), 57, s ? T_LOW : T_UP);
	if (txOn && act == s) { n = micLevel > 7000 ? 28 : micLevel / 250; c = RED; }
	else if (rxOpen && act == s) { n = rssi > 80 ? (rssi - 80) / 7 : 1; if (n > 28) n = 28; }
	if (n == last[s] && !redraw) return;
	last[s] = n;
	for (int i = 0; i < 28; i++) {
		if (i < n) fill(22 + i * 3, y, 2, 6, i > 20 && c == GREEN ? th[T_ACC] : c);
		else { box(22 + i * 3, y, 2, 2); fill(22 + i * 3, y + 2, 2, 2, mix(bgAt(y), GRAY, 1, 3)); box(22 + i * 3, y + 4, 2, 2); }
	}
}
static void drawSide(int s)
{
	char b[24], *p;
	const Chan *k = &cur[s];
	int y = CARD(s);
	bool sel = s == set.side, tx = txOn && act == s, rx = rxOpen && act == s && !txOn;
	u16 dim = mix(th[s ? T_LOW : T_UP], th[T_INK], 2, 3);
	setBg(y, 57, s ? T_LOW : T_UP);
	box(0, y, 160, 4);
	fill(0, y, 3, 57, tx ? RED : rx ? GREEN : sel ? th[T_ACC] : bg.hi);
	box(3, y + 4, 157, 41);
	/* first line: badge, name or mode, and what this side does */
	fill(7, y + 4, 12, 12, sel ? th[T_ACC] : GRAY);
	{ u16 t = th[T_INK]; int ok = bg.h; u16 a = bg.lo, c = bg.hi; bg.lo = bg.hi = sel ? th[T_ACC] : GRAY; text(&FS, 10, y + 5, s ? "B" : "A", sel ? 0 : t, sel ? 0 : t); bg.h = ok; bg.lo = a; bg.hi = c; }
	if (set.mr[s]) { p = num(b, set.ch[s] + 1, 3); if (!set.v[S_SHOW]) { *p++ = ' '; str(p, name[s]); } }
	else str(b, "VFO");
	text(&FM, 23, y + 2, b, th[T_NAME], th[T_NAME]);
	str(b, tx ? "TX" : rx ? "RX" : "");
	text(&FM, 154 - width(&FM, b), y + 2, b, tx ? RED : GREEN, tx ? RED : GREEN);
	/* frequency */
	u16 d1 = tx ? RED : rx ? GREEN : sel ? th[T_DIG + 1] : dim, d2 = tx ? RED : rx ? GREEN : sel ? th[T_DIG] : dim;
	if (typedN && sel) {
		for (int i = 0; i < typedN; i++) b[i] = typed[i];
		b[typedN] = 0;
		p = b;
		if (!set.mr[s] && typedN > 3) { for (int i = typedN; i > 3; i--) b[i] = b[i - 1]; b[3] = '.'; b[typedN + 1] = 0; }
		text(&FB, 14, y + 21, b, th[T_ACC], th[T_ACC]);
	} else {
		u32 f = tx ? k->tx : k->rx;
		freq(b, f, 5);
		char t[3] = { b[7], b[8] ? b[8] : 0, 0 };
		b[7] = 0;
		int x = text(&FB, 14, y + 21, b, d1, d2);
		text(&FM, x + 2, y + 25, t, d2, d2);
	}
	/* small signs at the right end */
	p = b;
	int yy = y + 19;
	field(&FS, 134, yy, 21, isAm(k) ? "AM" : k->wide ? "FM" : "NFM", dim, true);
	if (k->rxt != 0xFFFF || k->txt != 0xFFFF) field(&FS, 134, yy + 10, 21, isDcs(k->txt != 0xFFFF ? k->txt : k->rxt) ? "DCS" : "CT", dim, true);
	/* last line: meter, power, shift */
	box(3, y + 45, 157, 12);
	const char *why = txStop(s);
	str(b, k->tx > k->rx ? "+" : k->tx < k->rx ? "-" : "");
	field(&FS, 104, y + 43, 10, b, th[T_ACC], true);
	field(&FS, 117, y + 43, 38, why ? "RX only" : k->pwr == 2 ? "HIGH" : k->pwr ? "MID" : "LOW", why ? GRAY : k->pwr == 2 ? th[T_ACC] : dim, true);
}
static void drawNote(void)
{
	int w = width(&FM, note) + 20;
	setBg(52, 24, T_SEL);
	box((160 - w) / 2, 52, w, 24);
	text(&FM, (160 - w) / 2 + 10, 56, note, th[T_INK], th[T_INK]);
}
static void drawMain(void)
{
	drawStatus();
	drawSide(0);
	drawSide(1);
	drawMeter(0);
	drawMeter(1);
	if (note) drawNote();
	redraw = false;
}

/* ================= start picture: a fox, drawn from shapes ================= */
static void tri(int x0, int y0, int x1, int y1, int x2, int y2, u16 c)
{
	int t;
#define SW(a, b) (t = a, a = b, b = t)
	if (y0 > y1) { SW(y0, y1); SW(x0, x1); }
	if (y1 > y2) { SW(y1, y2); SW(x1, x2); }
	if (y0 > y1) { SW(y0, y1); SW(x0, x1); }
	for (int y = y0; y <= y2; y++) {
		int a = y2 == y0 ? x0 : x0 + (x2 - x0) * (y - y0) / (y2 - y0);
		int b = y < y1 ? x0 + (x1 - x0) * (y - y0) / (y1 - y0) : y2 == y1 ? x1 : x1 + (x2 - x1) * (y - y1) / (y2 - y1);
		if (a > b) SW(a, b);
		fill(a, y, b - a + 1, 1, c);
	}
}
static void bootScreen(void)
{
	setBg(0, 128, T_UP);
	bg.lo = th[T_LOW];
	box(0, 0, 160, 128);
	const u16 O = 0xF3E4, D = 0x9943, W = 0xFFDE;
	tri(46, 14, 50, 46, 70, 32, O); tri(114, 14, 110, 46, 90, 32, O);	/* ears */
	tri(50, 22, 53, 40, 62, 32, D); tri(110, 22, 107, 40, 98, 32, D);
	tri(48, 40, 112, 40, 80, 82, O); tri(60, 40, 100, 40, 80, 24, O);
	tri(48, 42, 72, 60, 78, 80, W); tri(112, 42, 88, 60, 82, 80, W);	/* cheeks */
	fill(64, 47, 5, 6, 0x18C3); fill(91, 47, 5, 6, 0x18C3);
	fill(66, 48, 2, 2, W); fill(93, 48, 2, 2, W);
	tri(75, 74, 85, 74, 80, 81, 0x18C3);
	text(&FM, 80 - width(&FM, "MIKA") / 2, 90, "MIKA", th[T_ACC], th[T_ACC]);
	const char *v = "RT-752  v" VERSION;
	text(&FS, 80 - width(&FS, v) / 2, 107, v, th[T_INK], th[T_INK]);
}

/* ================= spectrum ================= */
static bool specOn;
static u32 specMid;
static u8 specStep = 3, bins[80], fallN;
static const u16 specSteps[] = { 250, 500, 1000, 1250, 2500, 5000, 10000 };	/* per bin */
static u16 heat(u32 v)
{
	if (v < 16) return mix(0, 0x0010, v, 16);
	if (v < 40) return mix(0x0010, 0x07F0, v - 16, 24);
	if (v < 64) return mix(0x07F0, 0xFFE0, v - 40, 24);
	return v < 96 ? mix(0xFFE0, 0xF800, v - 64, 32) : 0xFFFF;
}
static u32 specFreq(int i) { return specMid + (i - 40) * (s32)specSteps[specStep]; }
static void specSweep(void)
{
	int top = 0;
	char b[24];
	for (int i = 0; i < 80 && specOn; i++) {
		u32 f = specFreq(i);
		if (f < 1800000 || f > 58000000) { bins[i] = 0; continue; }
		rfFreq(f);
		rfPins(f < 30000000 ? 0x2A : 0x1A);
		rfWrite(0x30, 0);
		rfWrite(0x30, 0xBFF1);
		wait(4);
		u16 v = rfRead(0x67) & 0x1FF;
		bins[i] = v < 40 ? 0 : v > 295 ? 255 : v - 40;
		if (bins[i] > bins[top]) top = i;
		if (keyNow != KNONE) return;
	}
	u32 lo = 0;
	for (int i = 0; i < 80; i++) lo += bins[i];
	lo /= 80;
	lo = lo > 12 ? lo - 12 : 0;
	/* bars: one column at a time */
	setBg(26, 46, T_UP);
	for (int i = 0; i < 80; i++) {
		int h = bins[i] > lo ? (bins[i] - lo) * 46 / 120 : 0;
		if (h > 46) h = 46;
		box(i * 2, 26, 2, 46 - h);
		if (h) { lcdWin(i * 2, 72 - h, 2, h); for (int y = h; y; y--) { u16 c = night(i == 40 ? 0xFFFF : mix(th[T_ACC], th[T_NAME], y, 46)); lcdPx(c); lcdPx(c); } lcdEnd(); }
		big.fall[fallN][i] = bins[i] > lo ? bins[i] - lo : 0;
	}
	lcdWin(0, 74, 160, 40);
	for (int r = 0; r < 40; r++) {
		const u8 *q = big.fall[(fallN + 40 - r) % 40];
		for (int i = 0; i < 80; i++) { u16 c = night(heat(q[i])); lcdPx(c); lcdPx(c); }
		feed();
	}
	lcdEnd();
	fallN = (fallN + 1) % 40;
	setBg(0, 14, T_ST);
	freq(b, specMid, 4);
	field(&FS, 4, 2, 70, b, th[T_INK], false);
	freq(b, specFreq(top), 4);
	field(&FS, 80, 2, 76, b, GREEN, true);
}
static void specDraw(void)
{
	char b[24], *p;
	setBg(0, 14, T_ST); box(0, 0, 160, 14);
	setBg(14, 114, T_UP); box(0, 14, 160, 12); box(0, 72, 160, 2);
	setBg(114, 14, T_ST); box(0, 114, 160, 14);
	p = num(b, (u32)specSteps[specStep] * 80 / 100, 1);
	str(p, " kHz wide");
	text(&FS, 4, 116, b, th[T_INK], th[T_INK]);
	str(b, "MENU tune");
	text(&FS, 156 - width(&FS, b), 116, b, th[T_ACC], th[T_ACC]);
	setBg(14, 114, T_UP);
	bg.lo = bg.hi = bgAt(20);
	box(0, 14, 160, 12);
	str(b, "center");
	text(&FS, 4, 15, b, GRAY, GRAY);
	str(b, "strongest");
	text(&FS, 156 - width(&FS, b), 15, b, GRAY, GRAY);
}
static void specOpen(void)
{
	mute();
	scanning = monitor = false;
	rfRx(set.side);
	rfWrite(0x43, 0x3048);
	specMid = cur[set.side].rx;
	memset(&big, 0, sizeof big);
	specOn = true;
	specDraw();
}
static void specKey(int k)
{
	u32 w = (u32)specSteps[specStep] * 40;
	if (k == KUP && specMid + w < 58000000) specMid += w;
	else if (k == KDOWN && specMid > 1800000 + w) specMid -= w;
	else if (k == K1 && specStep) specStep--;
	else if (k == K3 && specStep < 6) specStep++;
	else if (k == KMENU || k == KEXIT || k == KS1 || k == KS2) {
		specOn = false;
		if (k == KMENU) {
			int top = 0;
			for (int i = 1; i < 80; i++) if (bins[i] > bins[top]) top = i;
			int s = set.side;
			Chan c = cur[s];
			u32 f = specFreq(top), st = steps[set.v[S_STEP]];
			c.rx = c.tx = (f + st / 2) / st * st;
			c.rxt = c.txt = 0xFFFF;
			c.am = 0; c.ro = 0;
			set.vfo[s] = c;
			set.mr[s] = 0;
			touchSet();
		}
		loadSide(set.side);
		rfRx(set.side);
		redraw = true;
		return;
	} else return;
	memset(&big, 0, sizeof big);
	specDraw();
}

/* ================= menu ================= */
enum { M_SQL, M_STEP, M_PWR, M_BW, M_MODE, M_RXT, M_TXT, M_SHIFT, M_DUAL, M_SAVE, M_DEL, M_SCAN, M_THEME, M_LIGHT, M_BEEP, M_TOT, M_BUSY, M_TAIL, M_SHOW, M_SK1, M_SK2, M_UPD, M_ABOUT, M_N };
static const char *const mName[M_N] = { "Squelch", "Step", "Power", "Bandwidth", "Mode", "RX tone", "TX tone", "Repeater shift", "Dual watch", "Save to channel",
	"Delete channel", "In scan", "Theme", "Light", "Key beep", "TX time limit", "Busy lock", "Quiet tail", "Channels show", "Side key 1", "Side key 2", "Update mode", "About" };
static const u8 mSet[M_N] = { S_SQL + 1, S_STEP + 1, 0, 0, 0, 0, 0, 0, S_DUAL + 1, 0, 0, 0, S_THEME + 1, S_LIGHT + 1, S_BEEP + 1, S_TOT + 1, S_BUSY + 1, S_TAIL + 1, S_SHOW + 1, S_SK1 + 1, S_SK2 + 1, 0, 0 };
static bool menuOn, editing;
static u8 mi;
static s32 mv;
static const u16 ctcss[] = { 670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035, 1072, 1109, 1148, 1188, 1230, 1273, 1318, 1365, 1413, 1462, 1514,
	1567, 1598, 1622, 1655, 1679, 1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995, 2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541 };
static const u16 dcs[] = { 023, 025, 026, 031, 032, 036, 043, 047, 051, 053, 054, 065, 071, 072, 073, 074, 0114, 0115, 0116, 0122, 0125, 0131, 0132, 0134, 0143, 0145, 0152,
	0155, 0156, 0162, 0165, 0172, 0174, 0205, 0212, 0223, 0225, 0226, 0243, 0244, 0245, 0246, 0251, 0252, 0255, 0261, 0263, 0265, 0266, 0271, 0274, 0306, 0311, 0315,
	0325, 0331, 0332, 0343, 0346, 0351, 0356, 0364, 0365, 0371, 0411, 0412, 0413, 0423, 0431, 0432, 0445, 0446, 0452, 0454, 0455, 0462, 0464, 0465, 0466, 0503, 0506,
	0516, 0523, 0526, 0532, 0546, 0565, 0606, 0612, 0624, 0627, 0631, 0632, 0654, 0662, 0664, 0703, 0712, 0723, 0731, 0732, 0734, 0743, 0754 };
#define NC (s32)(sizeof ctcss / 2)
#define ND (s32)(sizeof dcs / 2)
static u16 toneAt(s32 i)
{
	if (!i) return 0xFFFF;
	if (--i < NC) return ctcss[i];
	i -= NC;
	return i < ND ? 0x2800 | dcs[i] : 0xA800 | dcs[i - ND];
}
static s32 toneIdx(u16 t) { for (s32 i = 0; i <= NC + 2 * ND; i++) if (toneAt(i) == t) return i; return 0; }
static const u32 shifts[] = { 0, 60000, 500000 };	/* 0.6 and 5 MHz */

static s32 mMax(int i)
{
	switch (i) {
	case M_PWR: return 2;
	case M_BW: case M_SCAN: return 1;
	case M_MODE: return 2;
	case M_RXT: case M_TXT: return NC + 2 * ND;
	case M_SHIFT: return 4;
	case M_SAVE: return 249;
	case M_DEL: case M_UPD: return 1;
	case M_ABOUT: return 0;
	default: return limits[mSet[i] - 1];
	}
}
static s32 mGet(int i)
{
	const Chan *k = &cur[set.side];
	switch (i) {
	case M_PWR: return k->pwr;
	case M_BW: return k->wide;
	case M_MODE: return k->am;
	case M_RXT: return toneIdx(k->rxt);
	case M_TXT: return toneIdx(k->txt);
	case M_SCAN: return k->scan;
	case M_SHIFT: for (int j = 1; j < 3; j++) { if (k->tx == k->rx + shifts[j]) return j * 2 - 1; if (k->tx + shifts[j] == k->rx) return j * 2; } return 0;
	case M_SAVE: return set.ch[set.side];
	case M_DEL: case M_UPD: case M_ABOUT: return 0;
	default: return set.v[mSet[i] - 1];
	}
}
static const char *const keyActs[] = { "Nothing", "Monitor", "Scan", "Spectrum", "PTT on side B", "Power", "Side A/B", "Next theme", "Night Red" };
static void mText(char *p, int i, s32 v)
{
	static const char *const light[] = { "Always", "5 s", "10 s", "20 s", "30 s", "60 s", "Off" };
	static const char *const tot[] = { "Off", "30 s", "1 min", "2 min", "3 min", "4 min", "5 min" };
	static const char *const sh[] = { "None", "+0.6 MHz", "-0.6 MHz", "+5 MHz", "-5 MHz" };
	const char *s = 0;
	switch (i) {
	case M_SQL: p = num(p, v, 1); if (!v) str(p, " (open)"); return;
	case M_STEP: { u32 x = steps[v]; p = num(p, x / 100, 1); *p++ = '.'; p = num(p, x % 100, 2); str(p, " kHz"); return; }
	case M_PWR: s = v == 2 ? "High" : v ? "Mid" : "Low"; break;
	case M_BW: s = v ? "Wide" : "Narrow"; break;
	case M_MODE: s = v == 2 ? "AM" : v ? "FM" : "Automatic"; break;
	case M_RXT: case M_TXT: toneStr(p, toneAt(v)); return;
	case M_SHIFT: s = sh[v]; break;
	case M_SAVE: { Chan t; char n[13]; n[0] = 0; bool u = chRead(set.side, v, &t, n); p = str(p, set.side ? "B " : "A "); p = num(p, v + 1, 3); *p++ = ' '; str(p, u ? n : "(empty)"); return; }
	case M_DEL: s = v ? "Yes, delete" : "No"; break;
	case M_UPD: s = v ? "Yes, restart" : "No"; break;
	case M_THEME: s = themeNames[v]; break;
	case M_LIGHT: s = light[v]; break;
	case M_TOT: s = tot[v]; break;
	case M_SHOW: s = v ? "Number only" : "Name"; break;
	case M_SK1: case M_SK2: s = keyActs[v]; break;
	case M_ABOUT: s = "MIKA v" VERSION; break;
	default: s = v ? "On" : "Off";
	}
	str(p, s);
}
static void loader(void);
static void applySide(void) { rfRx(set.side); redraw = true; }
static void mPut(int i, s32 v)
{
	int s = set.side;
	Chan *k = &cur[s];
	switch (i) {
	case M_PWR: k->pwr = v; break;
	case M_BW: k->wide = v; break;
	case M_MODE: k->am = v; break;
	case M_RXT: k->rxt = toneAt(v); break;
	case M_TXT: k->txt = toneAt(v); break;
	case M_SCAN: k->scan = v; break;
	case M_SHIFT: { u32 d = shifts[(v + 1) / 2]; k->tx = v & 1 ? k->rx + d : k->rx - d; break; }
	case M_SAVE: {
		Chan c = *k;
		if (!ham(c.tx)) c.ro = 1;	/* outside the US amateur bands: receive only, the CPS can change it */
		char n[13];
		if (set.mr[s]) memcpy(n, name[s], 13); else freq(n, c.rx, 4);
		chWrite(s, v, &c, n);
		set.ch[s] = v; set.mr[s] = 1;
		loadSide(s); touchSet(); applySide(); say("Saved");
		return; }
	case M_DEL: if (v && set.mr[s]) { chErase(s, set.ch[s]); set.mr[s] = 0; loadSide(s); touchSet(); applySide(); say("Deleted"); } return;
	case M_UPD: if (v) loader(); return;
	case M_ABOUT: return;
	default: set.v[mSet[i] - 1] = v; touchSet(); if (i == M_THEME) th = themes[v]; if (i == M_SQL) applySide(); return;
	}
	if (set.mr[s]) chWrite(s, set.ch[s], k, name[s]); else set.vfo[s] = *k;
	touchSet();
	applySide();
}
static void drawMenu(void)
{
	char b[32], *p;
	setBg(0, 14, T_ST);
	box(0, 0, 160, 14);
	text(&FS, 4, 2, "MENU", th[T_ACC], th[T_ACC]);
	p = num(b, mi + 1, 1); *p++ = '/'; num(p, M_N, 1);
	text(&FS, 156 - width(&FS, b), 2, b, th[T_INK], th[T_INK]);
	int first = mi < 2 ? 0 : mi > M_N - 3 ? M_N - 4 : mi - 1;
	for (int r = 0; r < 4; r++) {
		int i = first + r, y = 14 + r * 28, h = r < 3 ? 28 : 30;
		if (i == mi) setBg(y, h, T_SEL); else { setBg(14, 114, T_UP); bg.lo = th[T_LOW]; }
		box(0, y, 160, h);
		text(&FM, 8, y, mName[i], i == mi ? th[T_INK] : th[T_NAME], i == mi ? th[T_INK] : th[T_NAME]);
		mText(b, i, i == mi && editing ? mv : mGet(i));
		u16 c = i == mi && editing ? th[T_DIG + 1] : mix(bgAt(y + 20), th[T_INK], 3, 4);
		int x = 16;
		if (i == mi && editing) x = text(&FS, 8, y + 15, "> ", c, c);
		text(&FS, x, y + 15, b, c, c);
	}
	redraw = false;
}
static void menuKey(int k)
{
	int d = k == KUP ? 1 : k == KDOWN ? -1 : 0;
	if (editing) {
		s32 m = mMax(mi) + 1;
		if (d) { mv = (mv + d + m) % m; if (mi == M_THEME) th = themes[set.v[S_THEME] = mv]; }
		else if (k <= K9 && mi == M_SAVE) { mv = (mv + 1) * 10 % 1000 + k - 1; if (mv < 0 || mv > 249) mv = k ? k - 1 : 0; }
		else if (k == KMENU) { editing = false; menuOn = mi != M_SAVE && mi != M_DEL; mPut(mi, mv); }
		else if (k == KEXIT) { editing = false; if (mi == M_THEME) { setLoad(); th = themes[set.v[S_THEME]]; } }
		else return;
	} else {
		if (d) mi = (mi + M_N - d) % M_N;
		else if (k == KMENU) { if (setDirty) setSave(); editing = true; mv = mGet(mi); }
		else if (k == KEXIT) { menuOn = false; }
		else if (k <= K9) { static u8 l; l = l * 10 + k; if (l < 1 || l > M_N) l = k; if (l) mi = l - 1; }
		else return;
	}
	redraw = true;
}

/* ================= keys ================= */
static bool lit = true;
static u32 keyAt;
static void light(void) { keyAt = ms; if (!lit) { lit = true; HI(LIGHT); } }
static bool scanNext(int d)
{
	int s = set.side;
	if (!set.mr[s]) {
		u32 st = steps[set.v[S_STEP]];
		Chan *k = &set.vfo[s];
		s32 off = (s32)(k->tx - k->rx);
		k->rx = d > 0 ? (k->rx / st + 1) * st : (k->rx + st - 1) / st * st - st;
		if (k->rx < 1800000) k->rx = 58000000 / st * st;
		if (k->rx > 58000000) k->rx = (1800000 + st - 1) / st * st;
		k->tx = k->rx + off;
		cur[s] = *k;
		return true;
	}
	Chan c;
	for (int i = 0, n = set.ch[s]; i < 250; i++) {
		n = (n + d + 250) % 250;
		if (chRead(s, n, &c, name[s]) && (!scanning || c.scan)) { set.ch[s] = n; cur[s] = c; return true; }
		feed();
	}
	loadSide(s);
	return false;
}
static void stepKey(int d) { scanning = false; scanNext(d); touchSet(); applySide(); }
static void actKey(int a)
{
	int s = set.side;
	switch (a) {
	case 1: monitor = !monitor; break;
	case 2: scanning = !scanning; scanAt = ms; monitor = false; break;
	case 3: specOpen(); return;
	case 5: mPut(M_PWR, (cur[s].pwr + 1) % 3); return;
	case 6: set.side ^= 1; scanning = false; touchSet(); applySide(); break;
	case 7: set.v[S_THEME] = (set.v[S_THEME] + 1) % 12; th = themes[set.v[S_THEME]]; touchSet(); break;
	case 8: set.v[S_THEME] = set.v[S_THEME] == 10 ? 0 : 10; th = themes[set.v[S_THEME]]; touchSet(); break;
	}
	redraw = true;
}
static void digit(int d)
{
	int s = set.side, need = set.mr[s] ? 3 : 6;
	typed[typedN++] = '0' + d;
	typedAt = ms;
	scanning = false;
	redraw = true;
	if (typedN < need) return;
	u32 v = 0;
	for (int i = 0; i < typedN; i++) v = v * 10 + typed[i] - '0';
	typedN = 0;
	if (set.mr[s]) {
		Chan c;
		char n[13];
		if (v < 1 || v > 250 || !chRead(s, v - 1, &c, n)) { say("Empty channel"); return; }
		set.ch[s] = v - 1;
		loadSide(s);
	} else {
		v *= 100;	/* kHz to 10 Hz */
		if (v % 1000 == 200 || v % 1000 == 700) v += 50;	/* 12.5 and 6.25 kHz channels end in 2.5 */
		if (v < 1800000 || v > 58000000) { say("18 to 580 MHz"); return; }
		Chan *k = &set.vfo[s];
		k->rx = k->tx = v;
		cur[s] = *k;
	}
	touchSet();
	applySide();
}
static void onKey(int k, bool longPress)
{
	if (k == KHASH && longPress) { locked = !locked; say(locked ? "Keys locked" : "Unlocked"); return; }
	if (locked && k < KS1) { say("Hold # to unlock"); return; }
	if (specOn) { if (!longPress) specKey(k); return; }
	if (menuOn) { if (!longPress) menuKey(k); return; }
	if (longPress) {
		if (k == K1) actKey(2); else if (k == K2) actKey(3); else if (k == K4) actKey(5); else if (k == K5) actKey(1);
		else if (k == K8) actKey(7); else if (k == K7) actKey(8);
		else if (k == KS1 || k == KS2) actKey(1);
		return;
	}
	if (k <= K9) { digit(k); return; }
	typedN = 0;
	switch (k) {
	case KUP: stepKey(1); break;
	case KDOWN: stepKey(-1); break;
	case KMENU: menuOn = true; editing = scanning = false; redraw = true; break;
	case KAB: actKey(6); break;
	case KSTAR: actKey(2); break;
	case KS1: actKey(set.v[S_SK1]); break;
	case KS2: actKey(set.v[S_SK2]); break;
	case KEXIT:
		if (scanning || monitor) { scanning = monitor = false; redraw = true; break; }
		{ int s = set.side; set.mr[s] ^= 1;
		if (set.mr[s]) { loadSide(s); if (!set.mr[s] && !(set.mr[s] = scanNext(1))) say("No channels"); else set.mr[s] = 1; }
		loadSide(s); touchSet(); applySide(); }
	}
}
static bool pttWait;	/* released first, before it can transmit again */
static void keys(void)
{
	static u8 rd, down = KNONE;
	static u32 held;
	static bool done = true;
	while (rd != keyW) {
		u8 k = keyQ[rd++ & 15];
		bool pttB = k >= KS1 && k <= KS2 && set.v[k == KS1 ? S_SK1 : S_SK2] == 4;
		if (txOn) txEnd();
		if (down < KPTT && !done) { light(); beep(1000, 25); onKey(down, false); }
		down = k; done = false; held = ms;
		if (k == KNONE) { pttWait = false; done = true; }
		if ((k == KPTT || pttB) && !pttWait) {
			done = pttWait = true;
			if (keyNow != k) continue;	/* let go of already */
			light();
			typedN = 0;
			scanning = monitor = menuOn = editing = false;
			if (specOn) { specOn = false; loadSide(set.side); }
			txBegin(pttB ? 1 : set.side);
			redraw = true;
		} else if (k == KPTT) done = true;
	}
	if (txOn && keyNow == KNONE) txEnd();
	if (done || ms - held <= 700) return;
	if (down == KUP || down == KDOWN) { held = ms - 600; light(); if (!locked && !specOn) { if (menuOn) menuKey(down); else stepKey(down == KUP ? 1 : -1); } return; }
	done = true;
	light();
	beep(1500, 40);
	onKey(down, true);
}
static void knob(void)	/* channel knob: two contacts */
{
	static u8 st = 3;
	static s32 sum;
	static const signed char q[16] = { 0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0 };
	u8 v = IN(PC, 13) << 1 | IN(PC, 14);
	if (v == st) return;
	sum += q[st << 2 | v];
	st = v;
	if (v != 3) return;
	int d = sum >= 2 ? 1 : sum <= -2 ? -1 : 0;
	sum = 0;
	if (!d || locked || txOn) return;
	light();
	if (menuOn) menuKey(d > 0 ? KUP : KDOWN); else if (specOn) specKey(d > 0 ? KUP : KDOWN); else stepKey(d);
}

/* ================= cable ================= */
/* The factory's loader does all reading and writing. It stays on when the first flash sector starts with A4 49. */
static void loader(void)
{
	static const u8 f[2] = { 0xA4, 0x49 };
	txEnd();
	mute();
	if (setDirty) setSave();
	sfErase(0);
	sfWrite(0, f, 2);
	reboot();
}
static void cable(void)	/* a computer says hello: a seed, then six bytes hidden with the table */
{
	static const u8 hello[6] = { 0x5A, 0x33, 0x57, 0x96, 0xAC, 0xBB };
	if (!rxn || ms - rxt < 4) return;
	u8 r = rxb[0], i = 0;
	if (rxn >= 7) while (i < 6 && (u8)(rxb[i + 1] - kRandom[r++]) == hello[i]) i++;
	rxn = 0;
	if (i == 6) loader();
}

/* ================= the program ================= */
static void radioTask(void)
{
	static u32 at;
	if (ms - at < 10) return;
	at = ms;
	if (txOn) {
		static const u16 lim[] = { 0, 30, 60, 120, 180, 240, 300 };
		micLevel = rfRead(0x64);
		if (set.v[S_TOT] && ms - txStart > lim[set.v[S_TOT]] * 1000u) { txEnd(); say("Time limit"); beep(600, 200); }
		return;
	}
	static u32 lost;
	bool o = rfOpen();
	if (o) { rssi = rfRead(0x67) & 0x1FF; lost = ms; }
	if (o && !audio) {
		rfWrite(0x47, amNow ? 0x6740 : 0x6142);
		HI(AMP);
		LO(LED_RX);
		audio = rxOpen = true;
		light();
		redraw = true;
	} else if (!o && audio) {
		mute();
		rxOpen = false;
		redraw = true;
	}
	if (o) { scanAt = dualAt = ms; return; }
	bool quiet = ms - lost > 2000;	/* stay a moment after a signal */
	if (scanning) {
		if ((quiet || !rssi) && ms - scanAt > 60 && !(busyAt && ms - busyAt < 250)) {
			if (!scanNext(1)) { scanning = false; say("None to scan"); return; }
			rfRx(set.side);
			scanAt = ms;
			static u8 c;
			if (!(++c & 3)) { drawSide(set.side); }
		}
	} else if (set.v[S_DUAL] && !menuOn && quiet && ms - dualAt > 110 && !(busyAt && ms - busyAt < 250)) rfRx(act ^ 1);
}

int main(void)
{
	hwInit();
	wait(20);
	volts = battery();
	setLoad();
	th = themes[set.v[S_THEME]];
	lcdInit();
	rfInit();
	bootScreen();
	HI(LIGHT);
	if (set.spare) {
		u8 side = set.side;
		set.spare = 0;
		for (int s = 0; s < 2; s++) { set.side = s; set.mr[s] = 1; set.ch[s] = 249; if (!scanNext(1)) set.ch[s] = 0; }
		set.side = side;
	}
	loadSide(0);
	loadSide(1);
	beep(880, 60);
	beep(1175, 60);
	wait(1100);
	rfRx(set.side);
	redraw = true;
	light();
	pttWait = keyNow != KNONE;	/* held since switching on: not a wish to transmit */
	u32 bat = 0, met = 0;
	for (;;) {
		feed();
		cable();
		if (specOn) { keys(); if (specOn) { specSweep(); if (ms - keyAt > 300000) specKey(KEXIT); } continue; }
		keys();
		knob();
		radioTask();
		if (note && ms - noteAt > 1300) { note = 0; redraw = true; }
		if (typedN && ms - typedAt > 5000) { typedN = 0; redraw = true; }
		if (ms - bat > 1000) {
			bat = ms;
			u32 o = volts / 10;
			if (!txOn) volts = battery();
			if (o != volts / 10 && !menuOn && lit) drawStatus();
			if (setDirty && ms - setDirty > 3000 && !txOn && !editing) setSave();
		}
		static const u8 lt[] = { 0, 5, 10, 20, 30, 60, 1 };
		if (lit && set.v[S_LIGHT] && !txOn && !audio && ms - keyAt > lt[set.v[S_LIGHT]] * 1000u) { lit = false; LO(LIGHT); }
		if (redraw && !specOn) { if (menuOn) drawMenu(); else drawMain(); }
		if (ms - met > 80 && !menuOn && lit) { met = ms; if (!note) drawMeter(act); }
	}
}
