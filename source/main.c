/* MIKA for the Radtel RT-752. Copyright 2026 The MIKA Project. Apache License 2.0, see LICENSE. */
#include "hw.h"
#include "gen.h"
#include "link.h"

/* ================= settings and channels ================= */
enum { S_SQL, S_STEP, S_DUAL, S_THEME, S_LIGHT, S_BEEP, S_TOT, S_BUSY, S_SK1, S_SK2, S_SHOW, S_TAIL, S_MIC, S_ROGER, S_SAVER, S_BRIGHT, S_DIM, S_LAMP, S_WX, S_MENU, S_UD, S_KNOB, S_ZONE, S_RESUME, S_VIB, S_ARS, S_N,
	S_VOX = S_N, S_HANG, S_REC, S_SDARK, S_ALL };	/* these are kept behind the buttons, where v0.5 to v1.3 have zeros. S_SDARK, the last byte there: bit 0 no lamp while scanning, bit 1 no startup beep */
enum { H_0, H_S1 = 10, H_S2, H_HASH, H_R, H_EXIT, H_L, H_HELD, H_PSTAR = H_HELD, H_PR, H_PHASH, H_PL, H_N };	/* buttons: held down, then four that are pressed. L and R: the yellow keys */
#define NACT 24
#define NZONE 10
typedef struct {	/* 20 bytes; frequencies in 10 Hz */
	u32 rx, tx;
	u16 rxt, txt;	/* 0xFFFF none, up to 2541 CTCSS in 0.1 Hz, then DCS */
	u8 wide, am, pwr, scan, ro, zone, spare[2];	/* am: 0 automatic, 1 FM, 2 AM. zone: a zone, and a second one in the upper four bits */
} Chan;
typedef struct {
	u32 magic;
	u16 seq;
	u8 v[26];
	u16 ch[2];	/* channel number, 0-998: both sides use the same list */
	u8 mr[2], side, fresh, wx;	/* channel mode, selected side, first start, weather channel */
	/* What these settings know, for updates and for KITSUNE CPS: 1 since v0.6, 2 since v0.8, 3 since v1.4, 4 since v1.5 (the station list), 5 since
	 * v1.9 (the settings all radios share), 6 since v2.0 (scan lamp), 7 since v2.2 (startup beep), 8 since v2.5 ("Allow" in the menu),
	 * 9 since v2.7 (two zones for a channel), 10 since v2.8 (a zone for each side), 11 since v2.9 (how long it vibrates) */
	u8 rev;
	u8 zoneB;	/* the zone of side B; the one of A is S_ZONE */
	Chan vfo[2];
	char dtmf[18];
	u8 k[24];	/* what the buttons do */
	u16 fm, fmP[10];	/* FM broadcast: last one, and the presets up to v1.4, in 100 kHz */
	u16 sum;
} Set;
#define MAGIC 0x4D4B3739u	/* v0.5 and later. Older settings start over */
static Set set;
#define SV(i) (*((i) < S_N ? &set.v[i] : &set.k[H_N + (i) - S_N]))
#define ZN(s) (*((s) ? &set.zoneB : &set.v[S_ZONE]))	/* the zone chosen for a side, 0: all channels */
_Static_assert(offsetof(Set, zoneB) == 42 && offsetof(Set, vfo) == 44, "KITSUNE CPS knows these places");
static Chan cur[2];
static char name[2][13];
#define SETA 0x3F0000u
#define NCH 999
/* MIKA's own list of 999 channels is in a part of the flash chip the factory's firmware doesn't use. The sector behind it has
 * a mark and the names of the zones. On the first start the factory's two lists are copied; they stay as they are. */
#define CHAN 0x3E0000u
#define ZONES 0x3E8000u
static const char zMark[8] = "MIKA999";
#define SMALL __attribute__((noinline, minsize))	/* menu and lists: no speed is needed there, but the program space is limited */
static u32 chAddr(u32 n) { return CHAN + n * 32; }
static u32 oldAddr(u32 n) { return n < 250 ? 0x8000 + n * 32 : n < 500 ? 0xA000 + (n - 250) * 32 : n < 506 ? 0x9F40 + (n - 500) * 32 : 0xBF40 + (n - 506) * 32; }
static u32 setDirty;
static struct { u8 sec[4096]; } big __attribute__((aligned(4)));	/* one flash sector */

static const u32 steps[] = { 250, 500, 625, 833, 1000, 1250, 2500, 5000, 10000, 100000 };	/* 10 Hz */
static const u8 limits[S_ALL] = { 9, 9, 1, 11, 6, 1, 6, 1, NACT - 1, NACT - 1, 1, 1, 4, 1, 1, 4, 3, 1, 1, 4, 1, 1, NZONE, 2, 3, 1, 5, 4, 1, 3 };
/* The buttons as they come, the same on all MIKA and KITSUNE radios: 0 FM, 1 scan, 2 A/B, 3 channels or VFO, 4 copy, 5 weather, 6 power,
 * 7 VOX, 8 reverse, 9 last heard; upper side key power, held spectrum; lower side key weather, held monitor */
static const u8 keyDef[H_N] = { 20, 2, 6, 16, 10, 12, 5, 22, 13, 11, 3, 1, 13, 19, 14, 20, 2, 6, 16, 9 };
static const u8 setDef[S_N] = { 3, 5, 1, 0, 4, 1, 4, 0, 5, 12, 0, 1, 2, 0, 1, 4, 1, 1, 0, 2, 0, 0, 0, 0, 0, 1 };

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
static void toBcd(u8 *p, u32 v) { for (int i = 0; i < 4; i++) { u32 d = i < 3 ? v % 100 : v; v /= 100; p[i] = d / 10 << 4 | d % 10; } }

static bool tunes(u32 f) { return (f >= 1800000 && f <= 66000000) || (f >= 84000000 && f <= 130000000); }	/* the radio chip's two ranges */
static bool ham(u32 f) { return (f >= 14400000 && f <= 14800000) || (f >= 22200000 && f <= 22500000) || (f >= 42000000 && f <= 45000000); }
static bool gmrs(u32 f)	/* its 30 channels, not just anything between them */
{
	return ((f >= 46255000 && f <= 46272500) || (f >= 46755000 && f <= 46772500)) && (f - 46255000) % 1250 == 0;
}
/* The zones of a channel in one byte: none, one, or two different ones. One zone looks as it did up to v2.6 */
static u8 zones(u8 a, u8 b)
{
	if (a > NZONE) a = 0;
	if (b > NZONE || b == a) b = 0;
	return a ? a | b << 4 : b;
}
static bool chRead(u32 c, Chan *k, char *nm)
{
	u8 b[32];
	sfRead(chAddr(c), b, 32);
	k->rx = bcd(b);
	if (b[0] == 0xFF || !tunes(k->rx)) return false;
	k->tx = bcd(b + 4);
	if (!k->tx) k->tx = k->rx;
	k->rxt = b[8] | b[9] << 8;
	k->txt = b[10] | b[11] << 8;
	if (!k->rxt) k->rxt = 0xFFFF;
	if (!k->txt) k->txt = 0xFFFF;
	k->pwr = b[13] & 0x20 ? 2 : b[13] & 0x40 ? 1 : 0;
	k->wide = b[13] >> 4 & 1;
	k->scan = b[14] >> 3 & 1;
	k->am = k->zone = 0;
	k->ro = !ham(k->tx) && !gmrs(k->tx);	/* nobody has chosen yet: outside the US amateur bands and GMRS it only receives */
	if ((b[19] & 0xF0) == 0xA0) { k->ro = b[19] & 1; k->am = b[19] >> 1 & 3; k->zone = zones(b[17] & 15, b[17] >> 4); }	/* MIKA's own byte */
	if (k->am > 2) k->am = 0;
	if (nm) {
		int i = 0;
		for (; i < 12 && b[20 + i] >= 32 && b[20 + i] < 127; i++) nm[i] = b[20 + i];
		while (i && nm[i - 1] == ' ') i--;
		nm[i] = 0;
	}
	return true;
}
static void recStop(void);
static void sfUpdate(u32 a, const void *p, u32 n)	/* change a part of a flash sector */
{
	recStop();
	sfRead(a & ~4095u, big.sec, 4096);
	if (!memcmp(big.sec + (a & 4095), p, n)) return;
	memcpy(big.sec + (a & 4095), p, n);
	sfErase(a & ~4095u);
	sfWrite(a & ~4095u, big.sec, 4096);
}
static void chWrite(u32 c, const Chan *k, const char *nm)
{
	u8 b[32];
	sfRead(chAddr(c), b, 32);
	if (b[0] == 0xFF || !bcd(b)) { memset(b, 0, 32); b[12] = 0x80; memset(b + 20, ' ', 12); }
	toBcd(b, k->rx); toBcd(b + 4, k->tx);
	b[8] = k->rxt; b[9] = k->rxt >> 8; b[10] = k->txt; b[11] = k->txt >> 8;
	b[13] = (b[13] & 0x8F) | (k->pwr == 2 ? 0x20 : k->pwr == 1 ? 0x40 : 0) | k->wide << 4;
	b[14] = (b[14] & ~8) | k->scan << 3;
	b[17] = k->zone;
	b[19] = 0xA0 | k->ro | k->am << 1;
	if (nm) { memset(b + 20, ' ', 12); for (int i = 0; i < 12 && nm[i]; i++) b[20 + i] = nm[i]; }
	sfUpdate(chAddr(c), b, 32);
}
static void chErase(u32 c) { u8 b[32]; memset(b, 0xFF, 32); sfUpdate(chAddr(c), b, 32); }
static void chInit(void)
{
	char m[8];
	sfRead(ZONES, m, 8);
	if (!memcmp(m, zMark, 8)) return;
	for (int q = 0; q < 8; q++) {	/* 128 channels in a sector */
		memset(big.sec, 0xFF, 4096);
		for (int i = 0; i < 128 && q * 128 + i < 512; i++) {
			int n = q * 128 + i;
			u8 *b = big.sec + i * 32;
			sfRead(oldAddr(n), b, 32);
			bool own = (b[19] & 0xF0) == 0xA0;
			u32 f = b[0] == 0xFF ? 0 : bcd(b);
			if (!tunes(f) || (n >= 500 && !own)) memset(b, 0xFF, 32); else b[17] = 0;
		}
		sfErase(CHAN + q * 4096);
		sfWrite(CHAN + q * 4096, big.sec, 4096);
		feed();
	}
	memset(big.sec, 0, 128);
	memcpy(big.sec, zMark, 8);
	sfErase(ZONES);
	sfWrite(ZONES, big.sec, 128);	/* last: after a power cut it starts over */
}
static SMALL bool isIn(const Chan *k, int z) { return z && ((k->zone & 15) == z || k->zone >> 4 == z); }
static SMALL bool inZone(const Chan *k, int s) { return !ZN(s) || isIn(k, ZN(s)); }	/* the one of side s */
static char *zoneName(char *p, int z)	/* its end */
{
	int i = 0;
	if (z) sfRead(ZONES + 8 + (z - 1) * 12, p, 12);
	else memcpy(p, "All channels", 12);
	while (i < 12 && p[i] >= 32 && p[i] < 127) i++;
	while (i && p[i - 1] == ' ') i--;
	p[i] = 0;
	if (!i) { memcpy(p, "Zone ", 5); i = 5; if (z > 9) { p[i++] = '1'; z = 0; } p[i++] = '0' + z; p[i] = 0; }
	return p + i;
}
static s32 chFree(void)
{
	Chan k;
	for (u32 n = 0; n < NCH; n++) { if (!chRead(n, &k, 0)) return n; feed(); }
	return -1;
}

static void say(const char *s);
static void setSave(void)
{
	Set t;
	set.seq++;
	set.sum = sum16((u8 *)&set, offsetof(Set, sum));
	setDirty = 0;
	for (int i = 0; i < 3; i++) {	/* two copies, in turn; read back, and the other place if this one doesn't take it */
		u32 a = SETA + ((set.seq + i / 2) & 1) * 0x1000;
		sfErase(a);
		sfWrite(a, &set, sizeof set);
		sfRead(a, &t, sizeof t);
		if (!memcmp(&t, &set, sizeof t)) return;
	}
	say("Settings not saved");
}
static void touchSet(void) { setDirty = ms | 1; }
static void saveTask(void);
static void setLoad(void)
{
	Set t;
	bool ok = false;
	for (int i = 0; i < 2; i++) {
		sfRead(SETA + i * 0x1000, &t, sizeof t);
		if (t.magic != MAGIC || t.sum != sum16((u8 *)&t, offsetof(Set, sum))) continue;
		if (!ok || (int16_t)(t.seq - set.seq) > 0) { set = t; ok = true; }
	}
	if (!ok) {
		memset(&set, 0, sizeof set);
		memcpy(set.v, setDef, S_N);
		memcpy(set.k, keyDef, H_N);
		set.vfo[0] = (Chan){ 14652000, 14652000, 0xFFFF, 0xFFFF, 1, 0, 0, 1, 0 };
		set.vfo[1] = (Chan){ 44600000, 44600000, 0xFFFF, 0xFFFF, 1, 0, 0, 1, 0 };
		set.fresh = 1;	/* new: begin with the first channels */
	}
	if (set.fm < 875 || set.fm > 1080) set.fm = 1000;
	for (int i = 0; i < 10; i++) if (set.fmP[i] < 875 || set.fmP[i] > 1080) set.fmP[i] = 0;
	set.magic = MAGIC;
	if (!ok) setDirty = 1;
	set.dtmf[16] = 0;
	if (set.wx > 6) set.wx = 0;
	for (int i = 0; i < S_ALL; i++) if (SV(i) > limits[i]) SV(i) = 0;
	if (set.zoneB > NZONE) set.zoneB = 0;
	for (int i = 0; i < H_N; i++) if (set.k[i] >= NACT || set.k[i] == 4) set.k[i] = keyDef[i];
	for (int s = 0; s < 2; s++) {
		set.mr[s] &= 1;
		if (set.ch[s] >= NCH) set.ch[s] = 0;
		if (!tunes(set.vfo[s].rx)) set.vfo[s].rx = set.vfo[s].tx = 14652000;
	}
	set.side &= 1;
}

/* ================= radio ================= */
static u8 act;			/* side the radio is on now */
static bool txOn, rxOpen, audio, monitor, scanning, amNow, reverse, asleep, wxPeek;
static u16 gpioRf, rssi, micLevel;
static u8 pwrCal[4];	/* the factory's low, mid, high, half a watt */
static u32 txStart, busyAt, scanAt, dualAt, lostAt, keyAt;
static const char *note;
static u32 noteAt;
static bool redraw;

static void say(const char *s) { note = s; noteAt = ms; redraw = true; }
/* The radio chip's own switch lines: 0x20 and 0x10 low = UHF, VHF receiver on, 0x04 UHF transmitter, 0x02 supply,
 * 0x08 the vibration motor: always off again after a moment, and never on while transmitting */
static u8 motor;
static u16 pinsNow;
static u32 motorEnd;
enum { P_NONE, P_QUICK, P_LIST, P_HEARD, P_WX, P_COPY, P_DTMF, P_NAME, P_FM, P_ZONE, P_REC };
static u8 page;
static void fmStop(void);
static bool fmPlay;	/* the FM broadcast chip is on the speaker: 0x02 low */
static u32 vibF;	/* the frequency it has vibrated for */
static void rfPins(u16 v) { pinsNow = v; v |= motor; if (fmPlay) v &= ~2; if (v != gpioRf) { gpioRf = v; rfWrite(0x33, 0x100 | v); } }
static void still(void) { if (motor) { motor = 0; rfPins(pinsNow); } }
static void buzz(void)	/* as long as chosen: half a second, one, two */
{
	if (!set.v[S_VIB]) return;
	motor = 8;
	motorEnd = ms + (250u << set.v[S_VIB]);
	rfPins(pinsNow);
}
static bool isAm(const Chan *k) { return k->am == 2 || (!k->am && k->rx >= 10800000 && k->rx < 13700000); }
/* FCC 95.1767: the channels between the main ones are for 5 watts at 462 MHz and for half a watt, narrow, at 467 MHz */
static bool between(u32 f) { return gmrs(f) && (f - 46255000) % 2500; }
static u8 txPower(const Chan *k) { return !between(k->tx) ? k->pwr : k->tx > 46700000 ? 3 : k->pwr ? 1 : 0; }	/* 0 low, 1 medium, 2 high, 3 half a watt */
/* The same on every MIKA and KITSUNE radio: low 1 W, medium about half of high, high all the radio has. Low and medium are parts of
 * the factory's own levels, in 200ths, chosen with a watt meter. Measured: on 2 m 1.1, 6.95 and 12.5 W, on 70 cm 1.17, 6.65 and
 * 10.92 W. On 70 cm 132 made 0.59 W and 192 made 2.95 W. On 1.25 m the radio hasn't got a watt: the levels stay as they are */
static u8 txDrive(const Chan *k)
{
	static const u8 part[2][2] = { { 170, 207 }, { 148, 193 } };
	u8 p = txPower(k), v = pwrCal[p];
	return p > 1 || (k->tx > 17400000 && k->tx < 30000000) ? v : v * part[k->tx > 30000000][p] / 200;
}

/* Why this can't transmit, or 0. The VFO stays inside the US amateur bands and GMRS; a programmed channel may use the
 * ranges the power stages are made for. */
static const char *txStop(int s)
{
	const Chan *k = &cur[s];
	if (k->ro) return "Receive only";
	if (isAm(k)) return "No TX in AM";
	if (k->tx >= 16237500 && k->tx <= 16257500) return "Weather: RX only";
	if (!ham(k->tx) && !gmrs(k->tx) && (!set.mr[s] || !((k->tx >= 13600000 && k->tx < 17400000) || (k->tx >= 40000000 && k->tx < 48000000)))) return "Outside TX band";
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
	pwrCal[3] = pwrCal[0] / 2;	/* well below low, which is about 1 W on 70 cm. Not measured */
}
static void rfMic(void) { static const u8 g[] = { 8, 12, 16, 22, 28 }; rfWrite(0x7D, 0xE900 | g[set.v[S_MIC]]); }	/* half dB; 16 is the factory's */
static const Chan *cc(int s)	/* what this side listens to: with reverse, where the others transmit to the repeater */
{
	static Chan r;
	if (!reverse || s != set.side) return &cur[s];
	r = cur[s]; r.rx = r.tx; r.rxt = 0xFFFF;
	return &r;
}
static void drawMain(void);
static void rfFreq(u32 f) { rfWrite(0x38, f); rfWrite(0x39, f >> 16); }
static u32 recAt;
static void mute(void) { if (aMode == 1) { aMode = 3; recAt = ms; } if (!fmPlay) LO(AMP); rfWrite(0x47, 0x6042); audio = false; HI(LED_RX); }

static bool voxTx, voxArm;	/* the voice switched the transmitter on; it was quiet since the last time */
static void voxRegs(void)	/* the chip compares the microphone with these; the values are from the factory's ten levels */
{
	static const u8 t[5] = { 110, 65, 30, 15, 5 };
	static bool on;
	int l = SV(S_VOX);
	if (l) {
		rfWrite(0x79, 0x4000 | t[l - 1]);
		rfWrite(0x46, 0xA000 | (t[l - 1] + 16));
		rfWrite(0x31, 4);
	} else if (on) rfWrite(0x31, 0);
	on = l;
}
static void rfRx(int s)	/* receive on this side */
{
	static const u8 sq[10] = { 0, 1, 2, 5, 8, 30, 60, 75, 90, 105 };
	const Chan *k = cc(s);
	act = s;
	mute();
	rxOpen = asleep = wxPeek = false;
	amNow = isAm(k);
	rfPins(0x32);
	rfWrite(0x43, amNow ? (k->wide ? 0x0028 : 0x0048) : k->wide ? 0x3028 : 0x3048);
	rfWrite(0x48, k->wide ? 0xB3BA : 0xB3B7);
	rfWrite(0x4F, k->wide ? 0x2724 : 0x2D2A);
	rfWrite(0x13, amNow ? 0x03FF : 0x03DE);
	rfWrite(0x4A, amNow ? 0x5448 : 0x5430);
	rfFreq(k->rx);
	rfWrite(0x37, 0x9D1F);
	rfWrite(0x7E, 0x303E);	/* automatic gain: the spectrum holds it */
	rfWrite(0x32, 0x0244);
	rfWrite(0x51, 0);
	rfWrite(0x52, 0x128F);
	rfWrite(0x30, 0);
	rfWrite(0x30, 0xBDF1);
	u32 q = 0x12 + sq[set.v[S_SQL]];
	rfWrite(0x78, (q + 2) << 8 | q);
	rfTone(amNow ? 0xFFFF : k->rxt);
	rfPins(k->rx < 30000000 ? 0x22 : 0x12);
	busyAt = 0;
	voxRegs();
	dualAt = ms;
}
static bool rfOpen(void)	/* is there a signal for us? */
{
	const Chan *k = cc(act);
	u16 v = rfRead(0x0C);
	if (monitor || (!set.v[S_SQL] && page != P_FM)) return true;
	if (!(v & 2)) return false;
	busyAt = ms | 1;
	if (amNow || k->rxt == 0xFFFF) return true;
	if (!isDcs(k->rxt)) return v >> 10 & 1;
	return v >> 14 & 1;
}
static void loadSide(int s)
{
	name[s][0] = 0;
	if (set.mr[s] && !chRead(set.ch[s], &cur[s], name[s])) set.mr[s] = 0;
	if (!set.mr[s]) cur[s] = set.vfo[s];
}
static u32 ampAt;
static void tone(u32 hz, u32 t)
{
	if (txOn || aMode == 2) return;
	if (!audio && !fmPlay && ms - ampAt > 80) { HI(AMP); wait(35); }	/* the amplifier needs a moment to wake up */
	HI(AMP);
	ampAt = ms + t;
	toneOut(hz);
	wait(t);
	toneOut(0);
	if (!audio && !fmPlay) LO(AMP);
}
static void beep(u32 hz, u32 t) { if (set.v[S_BEEP]) tone(hz, t); }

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
	/* two cells: the charger ends at 8.4 V, but resting and running the radio a full pack is at 8.2 */
	static const u16 t[] = { 620, 690, 730, 750, 770, 790, 805, 820 };
	static const u8 p[] = { 0, 8, 25, 45, 62, 78, 90, 100 };
	if (volts <= t[0]) return 0;
	for (int i = 1; i < 8; i++) if (volts < t[i]) return p[i - 1] + (volts - t[i - 1]) * (p[i] - p[i - 1]) / (t[i] - t[i - 1]);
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
	recStop();
	act = s;
	asleep = wxPeek = false;
	txOn = true;
	txStart = ms;
	bool vhf = k->tx < 30000000;
	motor = 0;	/* never together with the transmitter */
	LO(LED_TX);
	rfPins(0x32);
	rfWrite(0x43, k->wide && txPower(k) != 3 ? 0x3028 : 0x3048);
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
	if (vhf) HI(VHF_PA); else { LO(VHF_PA); rfPins(0x36); }
	rfWrite(0x36, txDrive(k) << 8 | 0xFF);
	wait(5);
	rfWrite(0x50, 0x3B20);
	redraw = true;
	return true;
}
/* Tones on the air instead of the microphone; the caller switches the carrier on and off */
static void toneTx(u16 gain, u32 f1, u32 f2, u32 t)
{
	rfWrite(0x50, 0xBB20);
	rfWrite(0x70, gain);
	rfWrite(0x30, 0xC3FA);
	rfWrite(0x71, (f1 * 103244 + 5000) / 10000);
	if (f2) rfWrite(0x72, (f2 * 103244 + 5000) / 10000);
	rfWrite(0x50, 0x3B20);
	wait(t);
	rfWrite(0x50, 0xBB20);
}
static void dtmfSend(void)	/* the code, then the microphone; ends when PTT is let go */
{
	static const u16 lo[] = { 697, 770, 852, 941 }, hi[] = { 1209, 1336, 1477 };
	rfWrite(0x50, 0xBB20);
	u8 k = keyNow;	/* PTT, or a side key that is PTT for side B */
	drawMain();
	wait(250);	/* the repeater needs a moment */
	for (const char *c = set.dtmf; *c && k != KNONE && keyNow == k; c++) {
		int i = *c == '*' ? 9 : *c == '0' ? 10 : *c == '#' ? 11 : *c - '1';
		toneTx(0xC3C3, lo[i / 3], hi[i % 3], 100);
		wait(80);
	}
	rfWrite(0x70, 0);
	rfWrite(0x30, 0xC1FE);
	rfWrite(0x50, 0x3B20);
}
static void txEnd(void)
{
	if (!txOn) return;
	const Chan *k = &cur[act];
	rfWrite(0x50, 0xBB20);
	if (set.v[S_ROGER]) {
		u16 g = k->wide && txPower(k) != 3 ? 0xA000 : 0xC300;
		toneTx(g, 1540, 0, 80);
		toneTx(g, 1310, 0, 80);
		rfWrite(0x70, 0);
		rfWrite(0x30, 0xC1FE);
	}
	if (k->txt != 0xFFFF && set.v[S_TAIL]) {	/* 55 Hz closes the other side's squelch quietly */
		rfWrite(0x51, 0xB03B);
		rfWrite(0x07, 0x046F);
		wait(180);
	}
	LO(VHF_PA);
	rfPins(0x32);
	rfWrite(0x36, 0x00FF);
	rfWrite(0x30, 0);
	HI(LED_TX);
	txOn = voxTx = voxArm = false;
	rfRx(act);
	redraw = true;
}
static void audioOn(void)
{
	rfWrite(0x30, 0xBFF1);	/* with bit 9: the chip's audio output stage. Without it everything stays silent */
	rfWrite(0x47, amNow ? 0x6740 : 0x6142);
	HI(AMP);
	if (set.v[S_LAMP]) LO(LED_RX);
	audio = rxOpen = true;
}
static int dbm(u32 r) { return (int)r / 2 - 160; }

/* ================= drawing ================= */
static struct { int y, h; u16 lo, hi; } bg;	/* the gradient behind text and boxes */
static const u16 *th = themes[0];
static bool dim;	/* standby: the same picture in white on black, with very little light */
static const u16 thDim[13] = { 0, 0, 0, 0, 0, 0, 0x2104, 0x2104, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
static void theme(void) { th = dim && set.v[S_THEME] < 10 ? thDim : themes[set.v[S_THEME]]; }
enum { T_ST = 0, T_UP = 2, T_LOW = 4, T_SEL = 6, T_ACC = 8, T_NAME, T_DIG, T_INK = 12 };
#define GREEN 0x2EC9
#define RED 0xF9C7
#define GRAY 0x8C71

static u16 night(u16 c)	/* the two night themes show one color only */
{
	int t = set.v[S_THEME];
	if (t < 10 && !dim) return c;
	u32 l = ((c >> 11) * 2 * 77 + (c >> 5 & 63) * 150 + (c & 31) * 2 * 29) >> 8;	/* 0-63 */
	if (t < 10) return (l >> 1) << 11 | l << 5 | l >> 1;
	return t == 10 ? (l >> 1) << 11 : (l * 3 / 4) << 5;
}
static u16 recip[128];	/* 65536 / d, rounded up: this processor can't divide, and colors are mixed all the time */
static void mixInit(void) { for (u32 d = 2; d < 128; d++) recip[d] = 65535 / d + 1; }
static u16 mix(u16 a, u16 b, u32 n, u32 d)	/* a to b, d < 128 */
{
	if (d < 2) return n || !d ? b : a;
	u32 m = d - n, q = recip[d];
	return ((a >> 11) * m + (b >> 11) * n) * q >> 16 << 11 | ((a >> 5 & 63) * m + (b >> 5 & 63) * n) * q >> 16 << 5 | ((a & 31) * m + (b & 31) * n) * q >> 16;
}
/* Flicker: a part of the screen is put together in memory, 20 lines at a time, and only then sent to the display. */
static u16 bandPx[160 * 20];
static int bY = -1, bH, wx0, ww, wcx, wcy;
#define OUT(y, h) (bY >= 0 && ((y) + (h) <= bY || (y) >= bY + bH))
static void winB(int x, int y, int w, int h) { if (bY < 0) lcdWin(x, y, w, h); else { wx0 = x; ww = w; wcx = 0; wcy = y; } }
static void endB(void) { if (bY < 0) lcdEnd(); }
static inline void pxB(u16 c)
{
	if (bY < 0) { lcdPx(c); return; }
	if ((unsigned)(wcy - bY) < (unsigned)bH) bandPx[(wcy - bY) * 160 + wx0 + wcx] = c;
	if (++wcx == ww) { wcx = 0; wcy++; }
}
static void rdsPoll(void);
static void banded(void (*f)(int), int arg, int y, int h)
{
	bool rd = redraw;
	for (int e = y + h; y < e; y += 20) {
		bY = y;
		bH = e - y < 20 ? e - y : 20;
		redraw = true;
		f(arg);
		bY = -1;
		lcdWin(0, y, 160, bH);
		for (int i = 0; i < 160 * bH; i++) lcdPx(bandPx[i]);
		lcdEnd();
		feed();
		rdsPoll();
	}
	redraw = rd;
}
#define lcdWin winB
#define lcdPx pxB
#define lcdEnd endB
static void setBg(int y, int h, int t) { bg.y = y; bg.h = h; bg.lo = th[t]; bg.hi = th[t + 1]; }
static u16 bgAt(int y) { return mix(bg.hi, bg.lo, y - bg.y, bg.h - 1); }
static void box(int x, int y, int w, int h)	/* background */
{
	if (w <= 0 || OUT(y, h)) return;
	lcdWin(x, y, w, h);
	for (int j = 0; j < h; j++) { u16 c = night(bgAt(y + j)); for (int i = 0; i < w; i++) lcdPx(c); }
	lcdEnd();
	feed();
}
static void fill(int x, int y, int w, int h, u16 c)
{
	if (w <= 0 || OUT(y, h)) return;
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
		if (OUT(y, f->h)) { x += w; continue; }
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
/* The case covers the first rows of the screen: two when seen straight on, five from above. So the title line begins below them */
#define TOP 6
#define HEAD (TOP + 14)	/* end of the title line */
#define FOOT 115	/* the line at the bottom that says which keys do something */
#define CARDH 54
#define CARD(s) (HEAD + (s) * CARDH)

static void statusBody(int x0)
{
	(void)x0;
	char b[24], *p;
	setBg(0, HEAD, T_ST);
	box(0, 0, 160, HEAD);
	u16 ink = th[T_INK];
	p = str(b, txOn ? "TX " : reverse ? "INPUT" : monitor ? "MON" : aMode == 1 ? "REC" : scanning ? "SCAN" : SV(S_VOX) ? "VOX" : set.v[S_DUAL] ? "DUAL" : "RX");
	if (txOn) { u32 t = (ms - txStart) / 1000; p = num(p, t / 60, 1); *p++ = ':'; num(p, t % 60, 2); }
	int x = text(&FS, 4, TOP + 2, b, txOn ? RED : th[T_ACC], txOn ? RED : th[T_ACC]) + 5;
	p = str(b, "SQ");
	num(p, set.v[S_SQL], 1);
	x = text(&FS, x, TOP + 2, b, ink, ink) + 5;
	int pc = percent();
	p = num(b, volts / 100, 1); *p++ = '.'; p = num(p, volts / 10 % 10, 1); p = str(p, "V ");
	p = num(p, pc, 1); str(p, "%");
	int end = 136 - width(&FS, b);
	text(&FS, end, TOP + 2, b, ink, ink);
	if (locked) text(&FS, x, TOP + 2, "LOCK", ink, ink);
	u16 c = pc > 25 ? GREEN : RED;
	fill(139, TOP + 3, 16, 8, ink);
	box(140, TOP + 4, 14, 6);
	fill(155, TOP + 5, 2, 4, ink);
	fill(141, TOP + 5, 12 * pc / 100, 4, c);
}
static void drawStatus(void) { banded(statusBody, 0, 0, HEAD); }
static void zoneLine(int s)	/* where the meter is when there is something to measure: the zone of this side */
{
	char b[20], *p = zoneName(b, ZN(s));
	const Chan *k = &cur[s];
	bool in = inZone(k, s);
	if (ZN(s) && in && k->zone >> 4) p = str(p, " +");	/* in another one too */
	while (width(&FS, b) > 95) *--p = 0;
	u16 c = !in ? GRAY : s == set.side ? th[T_ACC] : mix(th[s ? T_LOW : T_UP], th[T_INK], 2, 3);
	field(&FS, 7, CARD(s) + 43, 96, b, c, false);
}
static void drawMeter(int s)
{
	static u8 last[2] = { 255, 255 };
	int y = CARD(s) + 45, n = 0;
	u16 c = GREEN;
	setBg(CARD(s), CARDH, s ? T_LOW : T_UP);
	if (set.mr[s] && !((txOn || rxOpen) && act == s)) {
		if (last[s] != 254 || redraw) { last[s] = 254; zoneLine(s); }
		return;
	}
	if (last[s] == 254) box(7, CARD(s) + 43, 96, 11);
	if (txOn && act == s) { n = micLevel > 7000 ? 28 : micLevel / 250; c = RED; }
	else if (rxOpen && act == s) {	/* 3 dB a bar; the 14th is S9 */
		int d = dbm(rssi) + 135;
		n = d < 3 ? 1 : d / 3;
		if (n > 28) n = 28;
		static u32 at;
		if (ms - at > 300 || redraw) {	/* S units: S9 is -93 dBm on these bands, 6 dB each */
			char b[8], *p = b;
			int v = dbm(rssi) + 93;
			at = ms;
			*p++ = 'S';
			if (v >= 5) { p = str(p, "9+"); num(p, (v + 5) / 10 * 10, 1); } else num(p, v < -53 ? 0 : (v + 57) / 6, 1);
			setBg(CARD(s), CARDH, s ? T_LOW : T_UP);
			field(&FS, 117, CARD(s) + 43, 38, b, GREEN, true);
		}
	}
	if (n == last[s] && !redraw) return;
	last[s] = n;
	for (int i = 0; i < 28; i++) {
		if (i < n) fill(22 + i * 3, y, 2, 6, i > 13 && c == GREEN ? th[T_ACC] : c);
		else { box(22 + i * 3, y, 2, 2); fill(22 + i * 3, y + 2, 2, 2, mix(bgAt(y), GRAY, 1, 3)); box(22 + i * 3, y + 4, 2, 2); }
	}
}
static void sideBody(int s)
{
	char b[24], *p;
	const Chan *k = cc(s);
	int y = CARD(s);
	bool sel = s == set.side, tx = txOn && act == s, rx = rxOpen && act == s && !txOn;
	u16 soft = mix(th[s ? T_LOW : T_UP], th[T_INK], 2, 3);
	setBg(y, CARDH, s ? T_LOW : T_UP);
	box(0, y, 160, 4);
	fill(0, y, 3, CARDH, tx ? RED : rx ? GREEN : sel ? th[T_ACC] : bg.hi);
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
	u16 d1 = tx ? RED : rx ? GREEN : sel ? th[T_DIG + 1] : soft, d2 = tx ? RED : rx ? GREEN : sel ? th[T_DIG] : soft;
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
	field(&FS, 134, yy, 21, isAm(k) ? "AM" : k->wide ? "FM" : "NFM", soft, true);
	if (k->rxt != 0xFFFF || k->txt != 0xFFFF) field(&FS, 134, yy + 10, 21, isDcs(k->txt != 0xFFFF ? k->txt : k->rxt) ? "DCS" : "CT", soft, true);
	/* last line: meter, power, shift */
	box(3, y + 45, 157, CARDH - 45);
	const char *why = txStop(s);
	str(b, k->tx > k->rx ? "+" : k->tx < k->rx ? "-" : "");
	field(&FS, 104, y + 43, 10, b, th[T_ACC], true);
	static const char *const pn[] = { "LOW", "MED", "HIGH", "LOW" };
	field(&FS, 117, y + 43, 38, rx ? "" : why ? "RX only" : pn[txPower(k)], why ? GRAY : txPower(k) == 2 ? th[T_ACC] : soft, true);
}
static void drawNote(void)
{
	int w = width(&FM, note) + 20;
	setBg(52, 24, T_SEL);
	box((160 - w) / 2, 52, w, 24);
	text(&FM, (160 - w) / 2 + 10, 56, note, th[T_INK], th[T_INK]);
}
static void sideAll(int s) { sideBody(s); drawMeter(s); if (note) drawNote(); }
static void drawSide(int s) { banded(sideAll, s, CARD(s), CARDH); }
static void drawMain(void)
{
	drawStatus();
	drawSide(0);
	drawSide(1);
	redraw = false;
}

/* ================= start picture: the Shiba Inu of the icon ================= */
static void bootScreen(void)
{
	setBg(0, 128, T_UP);
	bg.lo = th[T_LOW];
	box(0, 0, 160, 128);
	lcdWin(40, 13, 80, 74);
	for (int i = 0; i < 80 * 74; i++) {
		int v = shiba[i >> 1] >> (4 * (i & 1)) & 15;
		u16 b = bgAt(13 + i / 80);
		lcdPx(night(!v ? b : v > 6 ? shibaPal[v - 7] : mix(b, shibaPal[(v - 1) / 3], (v - 1) % 3 + 1, 4)));
	}
	lcdEnd();
	text(&FM, 80 - width(&FM, "MIKA") / 2, 94, "MIKA", th[T_ACC], th[T_ACC]);
	const char *v = "RT-752  v" VERSION;
	text(&FS, 80 - width(&FS, v) / 2, 112, v, th[T_INK], th[T_INK]);
}

/* ================= spectrum: always one whole band ================= */
/* The band is scanned once, step by step, from its lower to its upper end, and then the picture stays. Each column shows the strongest
 * step behind it. UP and DOWN go from peak to peak of this picture and listen there. Held, or in another band: a new scan */
static bool specOn;
typedef struct { char name[11]; u8 am, wide, raster; u16 step; u32 from, to; } Band;	/* raster: 2.5 kHz units, 0: the steps are the channels */
static const Band bands[] = {
	{ "10M HAM", 1, 0, 0, 500, 2800000, 2970000 },
	{ "6M HAM", 1, 0, 2, 1000, 5000000, 5400000 },
	{ "FM RADIO", 1, 2, 0, 20000, 8810000, 10790000 },	/* the FM chip plays it */
	{ "AIRCRAFT", 2, 1, 0, 2500, 11800000, 13700000 },
	{ "2M HAM", 1, 1, 2, 1250, 14400000, 14800000 },
	{ "EMERGENCY1", 1, 0, 1, 1250, 15080000, 15600000 },	/* police, fire, ambulance, local services */
	{ "EMERGENCY2", 1, 0, 1, 1250, 15600000, 16202500 },
	{ "WEATHER", 1, 1, 0, 2500, 16240000, 16255000 },
	{ "1.25M HAM", 1, 1, 2, 1250, 22200000, 22500000 },
	{ "70CM HAM", 1, 1, 1, 2500, 42000000, 48000000 },
	{ "GMRS", 1, 0, 0, 1250, 46255000, 46772500 },	/* only its 30 channels */
	{ "33CM HAM", 1, 1, 1, 2500, 90200000, 92800000 },
	{ "23CM HAM", 1, 1, 2, 5000, 124000000, 130000000 },
};
#define NBAND (int)(sizeof bands / sizeof bands[0])
#define SPY (HEAD + 14)
#define SPH 57
#define lvl big.sec	/* 0.5 dB, one per column */
#define spt ((u16 *)(big.sec + 160))	/* strongest step of the column */
#define redAt (big.sec + 480)	/* the red line */
#define seen (big.sec + 640)	/* the picture of the scan: lvl moves in the column that is listened to */
#define FMR (bands[bandNo].wide == 2)
static u8 bandNo = 4, specAm, specN, lvLo, lvHi, margin = 20, openLv, closeAt, dwell = 6;
static int specAt;	/* selected column, -1: none yet */
static int wish;	/* so many peaks to go on, up or down */
static u16 specPts;
static u32 specF;
static bool held, restart, sweeping, again;	/* a peak is selected; scan the band; it is being scanned; tune once more */
static void cable(void);
static bool fmStart(void);
static void openPage(int p);
static void keys(void);
static void knob(void);
static void light(void);

static u32 specFreq(int i) { const Band *b = &bands[bandNo]; u32 f = b->from + (u32)i * b->step; return b->from == 46255000 && i >= 15 ? f + 46755000 - 46273750 : f; }
static u8 level(void) { u16 v = rfRead(0x67) & 0x1FF; return v < 40 ? 0 : v > 295 ? 255 : v - 40; }
static void tuneTo(u32 f) { rfFreq(f); rfWrite(0x30, 0); rfWrite(0x30, 0xBDF1); }
/* The meter needs some milliseconds after every step before it shows the new frequency: see settle(). Then the average of two */
static u8 measure(u32 f)
{
	tuneTo(f);
	wait(dwell);
	u32 v = level();
	wait(1);
	return (v + level() + 1) / 2;
}
static bool falls;	/* the meter comes down to the value after tuning, never up */
static u8 look(int c, u32 f)	/* for the sweep: what is below the red line already needs no more time */
{
	if (!falls || specPts < 60 || !redAt[c]) return measure(f);
	tuneTo(f);
	wait(2);
	for (int i = 3, low = 0; i <= dwell; i++) {
		wait(1);
		u8 v = level();
		low = v < redAt[c] ? low + 1 : 0;
		if (low == 2) return lvl[c] < redAt[c] ? lvl[c] : v;
	}
	u32 v = level();
	wait(1);
	return (v + level() + 1) / 2;
}
static void settle(void)	/* how long the meter needs on this band: watch it come to rest in three places */
{
	const Band *b = &bands[bandNo];
	u8 t[3], v[32];
	falls = true;
	lvLo = 255;
	for (int k = 0; k < 3; k++) {
		tuneTo(b->from + (b->to - b->from) / 4 * (k + 1));
		for (int i = 0; i < 32; i++) { wait(1); v[i] = level(); }
		int sum = 0, i;
		for (i = 20; i < 32; i++) sum += v[i];
		sum /= 12;
		if (sum - 8 < lvLo) lvLo = sum > 8 ? sum - 8 : 0;
		for (i = 17; i >= 0; i--) {	/* four at a time: noise is not a change */
			int d = (v[i] + v[i + 1] + v[i + 2] + v[i + 3]) / 4 - sum;
			if (d > 6 || d < -6) break;
		}
		t[k] = i + 3;
		if ((v[1] + v[2] + v[3] + v[4]) / 4 + 6 < sum) falls = false;
		feed();
	}
	u8 hi = t[0] > t[1] ? t[0] : t[1], lo = t[0] < t[1] ? t[0] : t[1], m = t[2] > hi ? hi : t[2] < lo ? lo : t[2];
	if (lvLo > 175) lvLo = 175;
	lvHi = lvLo + 80;	/* until the first sweep is done */
	dwell = m < 4 ? 4 : m > 16 ? 16 : m;
}
static u8 noise(int c)	/* around a column: the average of what is below the average there */
{
	int a = c > 24 ? c - 24 : 0, b = c + 24 < specN ? c + 24 : specN - 1;
	u32 avg = 255;
	for (int n = 0; n < 3; n++) {
		u32 sum = 0, k = 0;
		for (int i = a; i <= b; i++) if (lvl[i] <= avg) { sum += lvl[i]; k++; }
		if (k) avg = (sum + k - 1) / k;
	}
	return avg;
}
static void redLine(void)
{
	for (int c = 0; c < specN; c++) {
		int v = noise(c) + margin;
		redAt[c] = v > 250 ? 250 : v;
		if (!(c & 15)) feed();
	}
}
static int specH(u8 v) { return v <= lvLo ? 0 : v >= lvHi ? SPH : (v - lvLo) * SPH / (lvHi - lvLo); }
static u16 heat(u32 v)	/* 0-63 */
{
	return v < 16 ? mix(0x0014, 0x05BF, v, 16) : v < 36 ? mix(0x05BF, 0x2EC9, v - 16, 20) : v < 50 ? mix(0x2EC9, 0xFFE0, v - 36, 14) : mix(0xFFE0, 0xF800, v - 50, 14);
}
static void specMark(int c, u16 color)	/* above a column; 0: none */
{
	int x = c * 160 / specN, w = (c + 1) * 160 / specN - x;
	setBg(HEAD, 128 - HEAD, T_UP);
	if (color) fill(x, SPY - 3, w, 2, color); else box(x, SPY - 3, w, 2);
}
static void specBar(int c)
{
	int x = c * 160 / specN, w = (c + 1) * 160 / specN - x, h = specH(lvl[c]), l = specH(redAt[c]);
	bool sel = c == specAt;
	setBg(HEAD, 128 - HEAD, T_UP);
	lcdWin(x, SPY, w, SPH);
	for (int y = SPH; y; y--) {
		u16 p = night(y <= h ? sel ? 0xFFFF : heat(y) : y == l ? mix(bgAt(SPY + SPH - y), RED, 2, 3) : bgAt(SPY + SPH - y));
		for (int i = 0; i < w; i++) lcdPx(p);
	}
	lcdEnd();
	specMark(c, sel ? held ? GREEN : th[T_ACC] : 0);
}
static void specBars(void) { for (int i = 0; i < specN; i++) { specBar(i); feed(); } }
static char specSt[12];	/* what it is doing, at the top right */
static u32 levelAt;	/* the level is shown there for a moment */
static void specShow(const char *t, u16 color) { setBg(0, HEAD, T_ST); field(&FS, 90, TOP + 2, 66, t, color, true); }
static void specState(const char *t) { str(specSt, t); if (!levelAt) specShow(specSt, GREEN); }
static bool isPeak(int c)
{
	u8 v = seen[c];
	return v >= redAt[c] && (!c || v >= seen[c - 1]) && (c == specN - 1 || v > seen[c + 1]);
}
static void specPeaks(void)	/* the scan is done: what is above the red line */
{
	char b[12];
	int n = 0;
	for (int c = 0; c < specN; c++) n += isPeak(c);
	str(n ? num(b, n, 1) : b, n ? n == 1 ? " PEAK" : " PEAKS" : "NO PEAKS");
	specState(b);
}
static void gate(void)	/* the selected peak is heard from just below the red line on, and until it is 5 dB below. Less if the line is near the noise */
{
	int l = redAt[specAt], o = l - (margin > 20 ? 4 : margin / 5), c = l - (margin > 20 ? 10 : margin / 2);
	openLv = o < 0 ? 0 : o;
	closeAt = c < 0 ? 0 : c;
}
static void specLevel(int d)	/* 6 and 9: how far above the noise a peak has to be. The red line moves at once */
{
	char b[8], *p = b;
	if (margin + d < 0) d = -margin;
	if (margin + d > 80) d = 80 - margin;
	margin += d;
	levelAt = ms | 1;
	if (!sweeping) {	/* else it comes with the end of the scan */
		for (int c = 0; c < specN; c++) { int v = redAt[c] + d; redAt[c] = v > 250 ? 250 : v; }
		specBars();
		if (held) gate(); else specPeaks();
	}
	if (margin) *p++ = '+';
	p = num(p, margin / 2, 1);
	str(p, " dB");
	specShow(b, th[T_INK]);
}
static void specRead(void)	/* the numbers below the picture */
{
	char b[24], *p;
	setBg(HEAD, 128 - HEAD, T_UP);
	u16 c = held ? GREEN : th[T_DIG];
	freq(b, specF, 5);
	char t[3] = { b[7], b[8], 0 };
	b[7] = 0;
	int x = text(&FB, 4, 94, b, c, c);
	text(&FM, x + 2, 98, t, c, c);
	field(&FS, 126, 93, 30, specAm == 2 ? "AM" : bands[bandNo].wide ? "FM" : "NFM", th[T_ACC], true);
	b[0] = 0;
	if (specAt >= 0) { p = b; *p++ = '-'; num(p, -dbm(lvl[specAt] + 40), 1); }
	field(&FS, 126, 103, 30, b, th[T_INK], true);
}
static void specTune(void) { mute(); rfWrite(0x7E, 0xB03E); rfPins(specF < 30000000 ? 0x22 : 0x12); rfWrite(0x43, bands[bandNo].wide ? 0x3028 : 0x3048); }
static void specFrame(int x)	/* all but the picture itself */
{
	(void)x;
	char b[24];
	const Band *d = &bands[bandNo];
	setBg(0, HEAD, T_ST); box(0, 0, 160, HEAD);
	text(&FS, 4, TOP + 2, d->name, th[T_ACC], th[T_ACC]);
	setBg(HEAD, 128 - HEAD, T_UP); box(0, HEAD, 160, 128 - HEAD);
	freq(b, d->from, 3); text(&FS, 2, HEAD, b, th[T_INK], th[T_INK]);
	freq(b, d->to, 3); text(&FS, 158 - width(&FS, b), HEAD, b, th[T_INK], th[T_INK]);
	text(&FS, 4, FOOT + 1, "2/5 band  6/9 level  MENU take", th[T_NAME], th[T_NAME]);
	specRead();
}
static void specStart(void)
{
	const Band *d = &bands[bandNo];
	restart = held = again = false;
	specAm = d->am;
	specPts = d->from == 46255000 ? 30 : (d->to - d->from) / d->step + 1;
	specN = specPts < 160 ? specPts : 160;
	memset(big.sec, 0, 800);	/* lvl, spt, redAt, seen */
	lvLo = 40; lvHi = 130;
	wish = 0;
	specAt = -1;
	specF = d->from;
	specTune();
	banded(specFrame, 0, 0, 128);
	specState("SCAN");
	settle();
}
static bool specBreak(void)	/* true: stop what you are doing */
{
	if (levelAt && ms - levelAt > 1500) { levelAt = 0; specShow(specSt, GREEN); }
	saveTask();
	cable();
	keys();
	if (specOn) knob();
	return !specOn || restart;
}
static void specScale(void)	/* the red line and the height of the picture */
{
	int top = 0, lo, hi;
	for (int i = 0; i < specN; i++) if (lvl[i] > top) top = lvl[i];
	redLine();
	lo = noise(specN / 2) - 8;
	if (lo < 0) lo = 0;
	hi = top + 8 < lo + 80 ? lo + 80 : top + 8;
	lvLo = lo;
	lvHi = hi > 255 ? 255 : hi;
	specBars();
}
static void specScan(void)	/* the whole band, once. A signal doesn't stop it */
{
	u32 at = 0;
	specStart();
	sweeping = true;
	for (int pass = 0; pass < 2; pass++) {	/* a quick look at one step of each column shows where the noise is. Then all steps */
		for (int c = 0; c < specN; c++) {
			int i = (u32)c * specPts / specN, to = pass ? (int)((u32)(c + 1) * specPts / specN) : i + 1, peak = -1, best = i;
			if (pass) {
				if (c) specMark(c - 1, 0);
				specMark(c, th[T_ACC]);
				if (ms - at > 120) {
					char b[12];
					at = ms;
					specF = specFreq(i);
					specRead();
					str(num(str(b, "SCAN "), c * 100 / specN, 1), "%");
					specState(b);
				}
			}
			for (; i < to; i++) {
				u32 f = specFreq(i);
				u8 v = look(c, f);
				if (pass && v >= redAt[c]) { u8 w = measure(f); if (w < v) v = w; }	/* not just a click: it has to be there twice */
				if (v > peak) { peak = v; best = i; }
				if (specBreak()) { sweeping = false; return; }
			}
			lvl[c] = peak;
			spt[c] = best;
			specBar(c);
		}
		specScale();
	}
	memcpy(seen, lvl, specN);
	sweeping = false;
	specMark(specN - 1, 0);
	specF = bands[bandNo].to;
	specRead();
	specPeaks();
	wish = wish > 0 ? 1 : wish < 0 ? -1 : 0;	/* UP or DOWN pressed meanwhile: now */
}
static void center(void)	/* the steps can lie beside a signal: find its middle */
{
	const Band *b = &bands[bandNo];
	s32 r = b->raster * 250, sum = 0, w = 1;
	if (!r) return;
	for (int i = -4; i <= 4; i++) {
		s32 o = i * (b->step / 5), v = measure(specF + o) - closeAt;
		if (v > 0) { w += v; sum += o * v; }
	}
	specF = (u32)((s32)specF + sum / w + r / 2) / r * r;
}
static Chan specChan(void) { return (Chan){ specF, specF, 0xFFFF, 0xFFFF, bands[bandNo].wide, specAm, cur[set.side].pwr, 1, 0 }; }
static void listenTo(void)
{
	int quiet = 0, s = set.side, n = 0;
	again = false;
	if (FMR) {
		set.fm = specF / 10000;
		if (!fmStart()) { held = false; specState("NO CHIP"); return; }
		light();
		specState("LISTEN");
		specRead();
		while (!specBreak() && held && !wish && quiet < 50) { wait(10); quiet = fmRead(11) >> 9 < 12 ? quiet + 1 : 0; }
		fmStop();
	} else {
		cur[s] = specChan();
		rfRx(s);
		wait(20);
		audioOn();
		light();
		specState("LISTEN");
		specRead();
		while (!specBreak() && held && !wish && !again && quiet < 50) {	/* half a second of nothing ends it */
			wait(10);
			u8 v = level();
			quiet = v < closeAt ? quiet + 1 : 0;
			if (++n == 16) { n = 0; lvl[specAt] = v; specBar(specAt); specRead(); }
		}
	}
	if (!specOn || txOn) return;
	specTune();
	rxOpen = false;
	if (restart || wish) return;
	if (held) specState("HOLD"); else specPeaks();
}
static bool specNext(int way)	/* to the next peak of the picture, from the last one to the first */
{
	int o = specAt, c = o < 0 && way < 0 ? specN : o;
	for (int n = 0; n < specN; n++) {
		c = (c + specN + way) % specN;
		if (!isPeak(c)) continue;
		specAt = c;
		specF = specFreq(spt[c]);
		held = true;
		if (o >= 0) { lvl[o] = seen[o]; specBar(o); }
		specBar(c);
		specRead();
		gate();
		return true;
	}
	return false;
}
static void specTask(void)	/* called again and again while the spectrum is open */
{
	static u32 at;
	if (restart) { specScan(); return; }
	if (specBreak()) return;
	bool go = wish;
	for (int way = wish > 0 ? 1 : -1; wish; wish -= way) if (!specNext(way)) { wish = 0; specPeaks(); return; }
	if (!held || (!go && !again && ms - at < (FMR ? 2000 : 100))) { wait(5); return; }
	if (go) specState("HOLD");
	u8 v = measure(specF);
	if (v >= openLv && measure(specF) >= openLv) {	/* it is there, or there again */
		if (go) center();
		listenTo();
	} else if (v != lvl[specAt]) { lvl[specAt] = v; specBar(specAt); specRead(); }
	again = false;
	at = ms;
}
static void specOpen(void)
{
	int s = set.side;
	u32 f = cur[s].rx;
	for (int i = 0; i < NBAND; i++) if (f >= bands[i].from && f <= bands[i].to) bandNo = i;
	scanning = monitor = reverse = false;
	recStop();
	still();
	rfRx(s);
	mute();
	specOn = restart = true;
}
static void specKey(int k)
{
	int s = set.side;
	switch (k) {
	case KUP: wish++; return;
	case KDOWN: wish--; return;
	case K2: bandNo = (bandNo + 1) % NBAND; restart = true; return;
	case K5: bandNo = (bandNo + NBAND - 1) % NBAND; restart = true; return;
	case K6: specLevel(6); return;	/* 3 dB */
	case K9: specLevel(-6); return;
	case K3: specAm = specAm == 2 ? 1 : 2; again = held; specRead(); return;
	case K7: if (held) { held = false; specBar(specAt); specRead(); specPeaks(); } return;	/* silence */
	case KMENU:	/* take it along */
		if (specAt < 0) { specState("UP/DOWN"); return; }	/* nothing is selected yet */
		if (FMR) { specOn = false; fmStop(); set.fm = specF / 10000; loadSide(s); rfRx(s); openPage(P_FM); touchSet(); return; }
		set.vfo[s] = specChan();
		if ((specAm == 2) == (specF >= 10800000 && specF < 13700000)) set.vfo[s].am = 0;
		set.mr[s] = 0;
		touchSet();
		/* fall through */
	case KEXIT: case KS1: case KS2:
		specOn = false;
		loadSide(s);
		rfRx(s);
		redraw = true;
	}
}

/* ================= recorder ================= */
/* What is received goes into the free end of the flash chip: a ring of sectors with one second each. The first 32 bytes of a
 * sector say what it is. Nothing of the factory's is overwritten: the ring begins behind the last sector with something else. */
#define RECA 0x2C0000u
#define RECS 288
typedef struct { u16 magic, part; u32 id, f; u16 len; s16 val; u8 idx, valid; char name[14]; } Rec;	/* len: 0xFFFF until it is complete */
static u16 recBase, recMax, recHead, recN, rSec, rPart, rPos;	/* first sector, how many, the next free one, entries in the list */
static u32 recId = 1;
static bool recOn, playing;
static u8 rMark;
static u32 playAt;
static u32 secAddr(u32 s) { return RECA + (recBase + s) * 4096; }
static bool recRead(u32 s, Rec *h) { sfRead(secAddr(s), h, 32); return h->magic == 0x4B4D && h->valid; }
static void recInit(void)
{
	Rec h;
	u8 b[32];
	u32 top = 0;
	aBuf = big.sec;
	recBase = RECS;
	while (recBase) {
		int n = 0;
		sfRead(RECA + (recBase - 1) * 4096, &h, 32);
		if (h.magic != 0x4B4D) {
			sfRead(RECA + (recBase - 1) * 4096 + 2048, b, 32);
			for (int i = 0; i < 32; i++) n += b[i] != 0xFF || ((u8 *)&h)[i] != 0xFF;
			if (n) break;
		}
		recBase--;
		feed();
	}
	recMax = RECS - recBase;
	if (recMax < 30) recMax = 0;
	for (u32 i = 0; i < recMax; i++) {
		sfRead(secAddr(i), &h, 32);
		if (h.magic == 0x4B4D && h.id < 0x7FFFFFFF && (h.id << 8) + h.part >= top) { top = (h.id << 8) + h.part; recHead = (i + 1) % recMax; recId = h.id + 1; }
	}
}
static void recWrite(u32 n)	/* n bytes from the ring into the sector, up to the end of a flash page */
{
	u32 a = secAddr(rSec);
	if (!rPos) {
		Rec h = { 0x4B4D, rPart, recId, cur[act].rx, 0xFFFF, aMark[rMark & 1].val, aMark[rMark & 1].idx, 0xFF, "" };
		memset(h.name, 0, 14);
		if (set.mr[act]) memcpy(h.name, name[act], 12);
		sfErase(a);
		sfWrite(a, &h, 32);
	}
	u32 o = aOut & 4095, k = 4096 - o < n ? 4096 - o : n;
	sfWrite(a + 32 + rPos, big.sec + o, k);
	if (n > k) sfWrite(a + 32 + rPos + k, big.sec, n - k);
	aOut += n;
	rPos += n;
	if (rPos == ASEC) {
		sfWrite(a + 12, &rPos, 2);
		rPos = 0; rPart++; rMark++;
		rSec = (rSec + 1) % recMax;
	}
}
static void recStop(void)
{
	if (!recOn) return;
	recOn = false;
	audioStop();
	u32 n, w;
	while ((n = (u16)(aIn - aOut)) && n <= 4096) { w = rPos ? 256 : 224; recWrite(n < w ? n : w); }
	if (!rPart && rPos < 1200) {	/* a crackle: not worth keeping */
		u8 z = 0;
		if (rPos) sfWrite(secAddr(rSec) + 17, &z, 1);
		return;
	}
	if (rPos) { sfWrite(secAddr(rSec) + 12, &rPos, 2); rSec = (rSec + 1) % recMax; }
	recHead = rSec;
	recId++;
}
static void recStart(void)
{
	static u32 f;
	if (!recMax || monitor || !set.v[S_SQL] || page == P_WX || page == P_COPY || page == P_REC || wxPeek) return;
	if (recOn && f == cur[act].rx && rPart < 120) { aMode = 1; return; }	/* the next one in the same conversation */
	recStop();
	f = cur[act].rx;
	rSec = recHead; rPart = rPos = rMark = 0;
	recOn = true;
	audioStart(1);
}
static void recTask(void)
{
	static u32 at, env;
	if (!recOn) return;
	if (ms - at >= 50) {	/* the level: loud quickly, soft slowly */
		at = ms;
		u32 p = aPeak;
		aPeak = 0;
		if (aMode == 3) p = env;
		env = p > env ? p : env - (env >> 5);
		u32 g = 1280000 / (env + 1);
		aGain = g > 1536 ? 1536 : g < 64 ? 64 : g;
	}
	for (u32 w; w = rPos ? 256 : 224, (u16)(aIn - aOut) >= w; ) { recWrite(w); if ((u16)(aIn - aOut) < 1500) break; }
	if (aMode == 3 && ms - recAt > 2500) recStop();	/* nobody answered */
}
static int recList(int skip, u16 *out, int max)	/* how many there are; the places of some, from the newest on */
{
	int n = 0;
	Rec h;
	for (u32 i = 1; i <= recMax; i++) {
		u32 s = (recHead + recMax - i) % recMax;
		if (!recRead(s, &h) || h.part) continue;
		if (n >= skip && n < skip + max) out[n - skip] = s;
		n++;
	}
	return n;
}
static bool recNext(u32 *s, Rec *h)	/* the sector that goes on from this one */
{
	Rec n;
	*s = (*s + 1) % recMax;
	if (!recRead(*s, &n) || n.id != h->id || n.part != h->part + 1) return false;
	*h = n;
	return true;
}
static u32 recSecs(u32 s) { Rec h; u32 n = 0; recRead(s, &h); do n += h.len > ASEC ? 0 : h.len; while (recNext(&s, &h)); return (n + 2000) / 4000; }
static void recDelete(u32 s) { Rec h; u8 z = 0; recRead(s, &h); do sfWrite(secAddr(s) + 17, &z, 1); while (recNext(&s, &h)); }
static Rec pHead;
static u32 pSec;
static u16 pPos;
static bool pMore;
static void playFill(void)
{
	while (pMore && (u16)(aIn - aOut) <= 4096 - 256) {
		u32 n = (pHead.len > ASEC ? 0 : pHead.len) - pPos, o = aIn & 4095;
		if (n > 256) n = 256;
		if (n > 4096 - o) n = 4096 - o;
		if (!n) { pPos = 0; pMore = recNext(&pSec, &pHead); continue; }
		sfRead(secAddr(pSec) + 32 + pPos, big.sec + o, n);
		pPos += n;
		aIn += n;
	}
}
static void playStart(u32 s)
{
	if (!recRead(s, &pHead)) return;
	still();
	mute();
	pSec = s;
	pPos = 0;
	pMore = true;
	aIn = aOut = 0;
	playFill();
	Rec h;	/* the first sector's: playFill may have read on */
	recRead(s, &h);
	aVal = h.val; aIdx = h.idx;
	HI(AMP);
	wait(35);
	audioStart(2);
	playing = true;
	playAt = ms;
	redraw = true;
}
static void playStop(void)
{
	if (!playing) return;
	playing = false;
	audioStop();
	LO(AMP);
	redraw = true;
	if (!txOn) rfRx(set.side);
}
static void listDraw(bool all);
static void playTask(void)
{
	static u32 at;
	u32 t = (ms - playAt) / 1000;
	playFill();
	if (!pMore && aIn == aOut) { wait(60); playStop(); return; }
	if (t != at) { at = t; if (page == P_REC && !redraw) listDraw(false); }	/* only its line: the time */
}

/* ================= settings of the menu ================= */
enum { M_SQL, M_STEP, M_PWR, M_BW, M_MODE, M_RXT, M_TXT, M_SHIFT, M_ARS, M_SAVE, M_NAME, M_DEL, M_SCAN, M_CZONE, M_ALLOW, M_ZONE, M_RESUME, M_DUAL, M_WX, M_BUSY, M_TAIL, M_TOT, M_MIC, M_ROGER,
	M_THEME, M_BRIGHT, M_LIGHT, M_DIM, M_LAMP, M_SLAMP, M_BEEP, M_SBEEP, M_VIB, M_MENU, M_SAVER, M_SHOW, M_SK1, M_SK2, M_UD, M_KNOB, M_VOX, M_HANG, M_REC, M_RECS, M_KEY, M_ABOUT = M_KEY + H_N, M_N };
static const char *const mName[M_N] = { "Squelch", "Frequency step", "Power", "Bandwidth", "Mode", "RX tone", "TX tone", "Repeater shift", "Auto shift (VFO)", "Save to channel", "Channel name",
	"Delete channel", "In scan", "Channel's zones", "Allow", "Zone", "Scan resumes", "Dual watch", "Weather alert", "Busy lock", "Quiet tail", "Time limit", "Microphone", "Roger beep",
	"Color theme", "Brightness", "Light goes off", "Standby screen", "Receive lamp", "Scan lamp", "Key beep", "Startup beep", "Vibrate on signal", "Menu closes", "Battery saver", "Channels show", "Press side key 1", "Press side key 2", "Round pad", "Knob", "VOX", "VOX ends after", "Record calls", "Recordings",
	"Hold 0", "Hold 1", "Hold 2", "Hold 3", "Hold 4", "Hold 5", "Hold 6", "Hold 7", "Hold 8", "Hold 9", "Hold side key 1", "Hold side key 2", "Hold #", "Hold yellow right", "Hold EXIT", "Hold yellow left",
	"Press *", "Press yellow right", "Press #", "Press yellow left", "About" };
static const u8 mSet[M_N] = { [M_SQL] = S_SQL + 1, [M_STEP] = S_STEP + 1, [M_ARS] = S_ARS + 1, [M_RESUME] = S_RESUME + 1, [M_DUAL] = S_DUAL + 1,
	[M_WX] = S_WX + 1, [M_BUSY] = S_BUSY + 1, [M_TAIL] = S_TAIL + 1, [M_TOT] = S_TOT + 1, [M_MIC] = S_MIC + 1, [M_ROGER] = S_ROGER + 1, [M_THEME] = S_THEME + 1,
	[M_BRIGHT] = S_BRIGHT + 1, [M_LIGHT] = S_LIGHT + 1, [M_DIM] = S_DIM + 1, [M_LAMP] = S_LAMP + 1, [M_SLAMP] = S_SDARK + 1, [M_BEEP] = S_BEEP + 1, [M_SBEEP] = S_SDARK + 1, [M_VIB] = S_VIB + 1, [M_MENU] = S_MENU + 1,
	[M_SAVER] = S_SAVER + 1, [M_SHOW] = S_SHOW + 1, [M_SK1] = S_SK1 + 1, [M_SK2] = S_SK2 + 1, [M_UD] = S_UD + 1, [M_KNOB] = S_KNOB + 1, [M_VOX] = S_VOX + 1, [M_HANG] = S_HANG + 1, [M_REC] = S_REC + 1 };
#define ISKEY(i) ((i) >= M_KEY && (i) < M_ABOUT)
static bool menuOn, editing;
static u8 mi;
static s32 mv, mvWas, md;	/* value being changed; number being typed */
static u8 mdN;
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
static const u32 shifts[] = { 0, 60000, 500000, 160000 };	/* 0.6, 5 and 1.6 MHz */
#define NSH (int)(sizeof shifts / sizeof shifts[0])

static SMALL s32 mMax(int i)
{
	switch (i) {
	case M_PWR: return 2;
	case M_BW: case M_SCAN: return 1;
	case M_MODE: return 2;
	case M_CZONE: return NZONE - 1;
	case M_ZONE: return NZONE;
	case M_ALLOW: return 1;
	case M_RXT: case M_TXT: return NC + 2 * ND;
	case M_SHIFT: return 2 * NSH - 2;
	case M_SAVE: return NCH - 1;
	case M_DEL: return 1;
	case M_ABOUT: case M_NAME: case M_RECS: return 0;
	case M_SLAMP: case M_SBEEP: return 1;
	default: return ISKEY(i) ? NACT - 1 : limits[mSet[i] - 1];
	}
}
static SMALL s32 mGet(int i)
{
	const Chan *k = &cur[set.side];
	switch (i) {
	case M_PWR: return k->pwr;
	case M_BW: return k->wide;
	case M_MODE: return k->am;
	case M_RXT: return toneIdx(k->rxt);
	case M_TXT: return toneIdx(k->txt);
	case M_SCAN: return k->scan;
	case M_SLAMP: return !(SV(S_SDARK) & 1);
	case M_SBEEP: return !(SV(S_SDARK) & 2);
	case M_CZONE: return k->zone ? (k->zone & 15) - 1 : 0;	/* where its list starts: what is chosen there is added or taken out */
	case M_ZONE: return ZN(set.side);
	case M_ALLOW: return !k->ro;
	case M_SHIFT: for (int j = 1; j < NSH; j++) { if (k->tx == k->rx + shifts[j]) return j * 2 - 1; if (k->tx + shifts[j] == k->rx) return j * 2; } return 0;
	case M_SAVE: { s32 n = set.mr[set.side] ? -1 : chFree(); return n < 0 ? set.ch[set.side] : n; }	/* a VFO goes to the first free one */
	case M_DEL: case M_ABOUT: case M_NAME: case M_RECS: return 0;
	default: return ISKEY(i) ? set.k[i - M_KEY] : SV(mSet[i] - 1);
	}
}
static const char *const keyActs[] = { "Nothing", "Monitor", "Scan", "Spectrum", "PTT on side B", "Power", "Switch A/B", "Next theme", "Night Red",
	"Channel list", "Copy frequency", "Last heard", "Weather", "Listen on input", "DTMF code", "Lock keys", "Channels / VFO", "Key list", "Squelch", "Zones", "FM broadcast", "Recordings", "VOX on/off", "Record on/off" };
static SMALL void mText(char *p, int i, s32 v)
{
	static const char *const light[] = { "Always on", "After 5 s", "After 10 s", "After 20 s", "After 30 s", "After 60 s", "Always off" };
	static const char *const tot[] = { "Off", "30 s", "1 min", "2 min", "3 min", "4 min", "5 min" };
	static const char *const sh[] = { "None", "+0.6 MHz", "-0.6 MHz", "+5 MHz", "-5 MHz", "+1.6 MHz", "-1.6 MHz" };
	static const char *const mt[] = { "Never", "After 10 s", "After 20 s", "After 30 s", "After 60 s" };
	static const char *const hg[] = { "1 s", "0.5 s", "1.5 s", "2 s", "3 s" };
	static const char *const vb[] = { "Off", "Half a second", "1 second", "2 seconds" };
	static const char *const dm[] = { "Black", "Very dim", "Dim", "Less dim" };
	const char *s = 0;
	if (ISKEY(i)) { str(p, keyActs[v]); return; }
	switch (i) {
	case M_SQL: p = num(p, v, 1); if (!v) str(p, " (open)"); return;
	case M_STEP: { u32 x = steps[v]; p = num(p, x / 100, 1); *p++ = '.'; p = num(p, x % 100, 2); str(p, " kHz"); return; }
	case M_PWR: s = v == 2 ? "High" : v ? "Medium" : "Low"; break;
	case M_BW: s = v ? "Wide" : "Narrow"; break;
	case M_MODE: s = v == 2 ? "AM" : v ? "FM" : "Automatic"; break;
	case M_RXT: case M_TXT: toneStr(p, toneAt(v)); if (v && v <= NC) { while (*p) p++; str(p, " Hz"); } return;
	case M_SHIFT: s = sh[v]; break;
	case M_SAVE: { Chan t; char n[13]; n[0] = 0; if (i != mi || !editing) { str(p, "Choose a number"); return; } bool u = chRead(v, &t, n); p = num(p, v + 1, 3); *p++ = ' '; str(p, u ? n : "(empty)"); return; }
	case M_DEL: s = v ? "Yes, delete" : "No"; break;
	case M_THEME: s = themeNames[v]; break;
	case M_NAME: s = name[set.side][0] ? name[set.side] : "None"; break;
	case M_ALLOW: s = v ? "Receive + transmit" : "Receive only"; break;
	case M_MIC: case M_BRIGHT: p = num(p, v + 1, 1); str(p, " of 5"); return;
	case M_VOX: if (!v) { s = "Off"; break; } p = num(p, v, 1); str(p, v == 1 ? " of 5 (loud voice)" : v == 5 ? " of 5 (quiet voice)" : " of 5"); return;
	case M_HANG: s = hg[v]; break;
	case M_RECS: s = "Listen to them"; break;
	case M_DIM: s = dm[v]; break;
	case M_VIB: s = vb[v]; break;
	case M_LIGHT: s = light[v]; break;
	case M_MENU: s = mt[v]; break;
	case M_TOT: s = tot[v]; break;
	case M_SHOW: s = v ? "Number only" : "Name"; break;
	case M_SK1: case M_SK2: s = keyActs[v]; break;
	case M_ZONE: zoneName(p, v); return;
	case M_CZONE: {
		const Chan *k = &cur[set.side];
		if (i == mi && editing) {
			zoneName(p, v + 1);
			return;
		}
		if (!k->zone) { s = "None"; break; }
		p = zoneName(p, k->zone & 15);
		if (k->zone >> 4) zoneName(str(p, " + "), k->zone >> 4);
		return; }
	case M_RESUME: s = v == 2 ? "Stays on a signal" : v ? "After 5 s" : "After the signal"; break;
	case M_UD: s = v ? "Swapped" : "Normal"; break;
	case M_KNOB: s = v ? "Reversed" : "Normal"; break;
	case M_ABOUT: s = "MIKA v" VERSION; break;
	default: s = v ? "On" : "Off";
	}
	str(p, s);
}
static void lightSet(void);
static int wxBest(void);
static void zoneSet(int z);
static void zoneCount(void);
static u16 zCount[NZONE + 1];	/* channels in each zone, 0: all of them */
static void openPage(int p);
static void applySide(void) { rfRx(set.side); redraw = true; }
static SMALL void mPut(int i, s32 v)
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
	case M_CZONE: {
		u8 a = k->zone & 15, b = k->zone >> 4;
		if (a == v) a = 0; else if (b == v) b = 0; else if (!a) a = v; else if (!b) b = v; else { say("In two already"); return; }
		k->zone = zones(a, b);
		break; }
	case M_ALLOW: k->ro = !v; break;
	case M_SHIFT: { u32 d = shifts[(v + 1) / 2]; k->tx = v & 1 ? k->rx + d : k->rx - d; break; }
	case M_SAVE: {
		Chan c = *k;
		if (!ham(c.tx) && !gmrs(c.tx) && !set.mr[s]) c.ro = 1;	/* outside the US amateur bands and GMRS: receive only, until it is changed in menu 15 or the CPS */
		char n[13];
		if (set.mr[s]) memcpy(n, name[s], 13); else freq(n, c.rx, 4);
		chWrite(v, &c, n);
		set.ch[s] = v; set.mr[s] = 1;
		loadSide(0); loadSide(1); touchSet(); applySide(); say("Saved");
		return; }
	case M_DEL: if (v && set.mr[s]) { chErase(set.ch[s]); set.mr[s] = 0; loadSide(0); loadSide(1); touchSet(); applySide(); say("Deleted"); } return;
	case M_ZONE: zoneSet(v); return;
	case M_ABOUT: return;
	case M_SLAMP: SV(S_SDARK) = (SV(S_SDARK) & 2) | !v; touchSet(); return;
	case M_SBEEP: SV(S_SDARK) = (SV(S_SDARK) & 1) | (v ? 0 : 2); touchSet(); return;
	default:
		if (ISKEY(i)) { set.k[i - M_KEY] = v; touchSet(); return; }
		SV(mSet[i] - 1) = v;
		touchSet();
		theme();
		if (i == M_REC && !v) recStop();
		if (i == M_VOX) applySide();
		if (i == M_WX && v) { set.wx = wxBest(); loadSide(s); applySide(); }
		if (i == M_MIC) rfMic();
		if (i == M_VIB) buzz();	/* this is how it feels */
		if (i == M_BRIGHT) lightSet();
		if (i == M_SQL) applySide();
		return;
	}
	reverse = false;
	if (set.mr[s]) { chWrite(set.ch[s], k, name[s]); if (set.mr[!s] && set.ch[!s] == set.ch[s]) cur[!s] = *k; } else set.vfo[s] = *k;
	touchSet();
	applySide();
	if (i == M_ALLOW && v && txStop(s)) say(txStop(s));	/* the choice is kept, but the radio can't there */
}
static SMALL void head(const char *l, const char *r)
{
	setBg(0, HEAD, T_ST);
	box(0, 0, 160, HEAD);
	text(&FS, 4, TOP + 2, l, th[T_ACC], th[T_ACC]);
	text(&FS, 156 - width(&FS, r), TOP + 2, r, th[T_INK], th[T_INK]);
}
static SMALL void pageBg(void) { setBg(HEAD, 128 - HEAD, T_UP); bg.lo = th[T_LOW]; }
static SMALL void foot(const char *s) { pageBg(); box(0, FOOT, 160, 128 - FOOT); text(&FS, 80 - width(&FS, s) / 2, FOOT + 1, s, th[T_NAME], th[T_NAME]); }
#define LISTY (HEAD + 1)	/* the first line of a list */
#define LINEH 15
/* A line of a list in the larger letters. mark: 0 none, 1 a place for it, 2 this is the one that is set */
static SMALL void line(int y, bool sel, const char *l, const char *r, int mark)
{
	int x = 8;
	if (sel) setBg(y, LINEH, T_SEL); else pageBg();
	box(0, y, 160, LINEH);
	if (sel) fill(0, y, 3, LINEH, th[T_ACC]);
	u16 c = sel ? th[T_INK] : th[T_NAME];
	if (mark) { if (mark == 2) fill(8, y + 5, 6, 6, sel ? th[T_INK] : th[T_ACC]); x = 19; }
	if (x + width(&FM, l) > 158) x = text(&FS, x, y + 2, l, c, c); else x = text(&FM, x, y, l, c, c);
	int w = width(&FS, r);
	if (x + 5 + w > 155) return;	/* no room: it is there when the line is chosen */
	c = sel ? c : mix(bgAt(y + 7), th[T_INK], 3, 4);
	text(&FS, 155 - w, y + 2, r, c, c);
}

/* ================= the menu on the screen ================= */
/* Groups, the settings of a group, the choices for a setting. The numbers are the same as before there were groups: typing one goes to that setting */
enum { G_CH, G_RX, G_TX, G_SND, G_SCR, G_KEY, G_ABOUT, G_N };
static const char *const gName[G_N] = { "Channel", "Receiving", "Transmitting", "Sounds", "Screen", "Buttons", "About" };
#define HK(h) (M_KEY + (h))
static const u8 mOrd[] = { M_PWR, M_RXT, M_TXT, M_SHIFT, M_BW, M_MODE, M_ALLOW, M_SCAN, M_CZONE, M_NAME, M_SAVE, M_DEL,
	M_ZONE, M_SQL, M_STEP, M_RESUME, M_DUAL, M_WX, M_REC, M_RECS,
	M_TOT, M_VOX, M_HANG, M_MIC, M_BUSY, M_TAIL, M_ROGER, M_ARS,
	M_SBEEP, M_BEEP,
	M_THEME, M_BRIGHT, M_LIGHT, M_DIM, M_SHOW, M_MENU, M_LAMP, M_SLAMP, M_VIB, M_SAVER,
	M_SK1, HK(H_S1), M_SK2, HK(H_S2), HK(H_PL), HK(H_L), HK(H_PR), HK(H_R), HK(H_PSTAR), HK(H_PHASH), HK(H_HASH), HK(H_EXIT),
	HK(0), HK(1), HK(2), HK(3), HK(4), HK(5), HK(6), HK(7), HK(8), HK(9), M_UD, M_KNOB,
	M_ABOUT };
static const u8 gAt[G_N + 1] = { 0, 12, 20, 28, 30, 40, 64, 65 };
_Static_assert(sizeof mOrd == M_N && M_N == 65, "every setting once");
static u8 mg;
static bool mIn;	/* the settings of group mg are shown */
static SMALL int mPos(void) { int p = 0; while (mOrd[p] != mi) p++; return p; }
static void mGo(int i) { mi = i; mIn = true; for (mg = 0; mPos() >= gAt[mg + 1]; mg++) ; }
static bool chOnly(int i) { return !set.mr[set.side] && (i == M_NAME || i == M_DEL || i == M_SCAN || i == M_CZONE || i == M_ALLOW); }
static SMALL bool mOnOff(int i) { char b[32]; if (mMax(i) != 1) return false; mText(b, i, 1); return b[0] == 'O' && b[1] == 'n' && !b[2]; }
static const char *mLabel(int i) { return i == M_ZONE ? set.side ? "Zone B" : "Zone A" : mName[i]; }
static void sideName(char *p, bool all)	/* A 001 REPEATER 1 */
{
	int s = set.side;
	*p++ = s ? 'B' : 'A'; *p++ = ' ';
	if (!set.mr[s]) { str(p, "VFO"); return; }
	p = num(p, set.ch[s] + 1, 3);
	if (all) { *p++ = ' '; str(p, name[s]); }
}
/* The choices, as lines of the list: all but one for the buttons, since PTT on side B can't be on a held key */
#define GAP(i) (ISKEY(i) ? 4 : 0x7FFF)
#define LINES(i) (mMax(i) + !ISKEY(i))
static SMALL void menuBody(int x0)
{
	(void)x0;
	char b[32], c[24];
	pageBg();
	box(0, HEAD, 160, LISTY - HEAD);
	if (!mIn) {
		head("MENU", "");
		for (int i = 0; i < G_N; i++) {
			c[0] = 0;
			if (i == G_CH) sideName(c, false); else if (i == G_ABOUT) str(c, "v" VERSION);
			line(LISTY + i * LINEH, i == mg, gName[i], c, 0);
		}
		pageBg(); box(0, LISTY + G_N * LINEH, 160, 128 - LISTY - G_N * LINEH);
		return;
	}
	num(str(c, "Menu "), mi + 1, 1);
	int y = LISTY;
	if (editing) {
		head(mLabel(mi), c);
		int gap = GAP(mi), n = LINES(mi), at = mv - (mv > gap), top = at < 3 || n < 7 ? 0 : at > n - 4 ? n - 6 : at - 2;
		for (int r = top; r < top + 6 && r < n; r++, y += LINEH) {
			int v = r + (r >= gap);
			bool on = mi == M_CZONE ? isIn(&cur[set.side], v + 1) : v == mvWas && mi != M_SAVE && mi != M_DEL;
			mText(b, mi, v);
			c[0] = 0;
			if (mi == M_ZONE) num(c, zCount[v], 1);
			line(y, v == mv, b, c, on ? 2 : 1);
		}
		pageBg(); box(0, y, 160, FOOT - y);
		foot(mi == M_CZONE ? "MENU in/out   EXIT done" : mi == M_SAVE ? "0-9 number   MENU save" : mi == M_RXT || mi == M_TXT ? "0-9 type it   MENU choose" : "MENU choose   EXIT cancel");
		return;
	}
	if (mg == G_CH) sideName(b, true); else str(b, gName[mg]);
	head(b, c);
	int a = gAt[mg], n = gAt[mg + 1] - a, at = mPos() - a, top = at < 3 || n < 6 ? 0 : at > n - 3 ? n - 5 : at - 2;
	for (int r = top; r < top + 5 && r < n; r++) {
		int i = mOrd[a + r];
		if (chOnly(i)) str(b, "Only for channels"); else mText(b, i, mGet(i));
		if (r != at) { line(y, false, mLabel(i), b, 0); y += LINEH; continue; }
		setBg(y, 32, T_SEL);
		box(0, y, 160, 32);
		fill(0, y, 3, 32, th[T_ACC]);
		text(&FM, 8, y + 1, mLabel(i), th[T_INK], th[T_INK]);
		const Font *f = width(&FM, b) > 140 ? &FS : &FM;
		text(f, 16, y + (f == &FM ? 16 : 18), b, th[T_DIG + 1], th[T_DIG + 1]);
		y += 32;
	}
	pageBg(); box(0, y, 160, FOOT - y);
	foot(mi == M_ABOUT ? "EXIT back" : mi == M_NAME || mi == M_RECS ? "MENU open   EXIT back" : mOnOff(mi) ? "MENU on/off   EXIT back" : "MENU change   EXIT back");
}
static void menuAll(int x) { menuBody(x); if (note) drawNote(); }
static void drawMenu(void) { banded(menuAll, 0, 0, 128); redraw = false; }
static void mShow(void)	/* the theme and the brightness are shown while choosing */
{
	if (mi == M_THEME) { set.v[S_THEME] = mv; theme(); }
	if (mi == M_BRIGHT) { set.v[S_BRIGHT] = mv; lightSet(); }
}
static int toneTyped(const char *t, int n)	/* the first tone that starts with these digits: 885 is 88.5, 023 is D023N. 0: none */
{
	char b[8];
	for (int v = 1; v <= NC + 2 * ND; v++) {
		int j = 0;
		toneStr(b, toneAt(v));
		for (const char *p = b; *p && j < n; p++) { if (*p == 'D' || *p == '.') continue; if (*p != t[j]) break; j++; }
		if (j == n) return v;
	}
	return 0;
}
static SMALL void mPick(int k)	/* a key while the choices are shown */
{
	static char t[4];
	static u32 at;
	int gap = GAP(mi), n = LINES(mi), q = mv - (mv > gap);
	if (k == KUP || k == KDOWN || k == KX || k == KAB) {
		if (k == KUP || k == KDOWN) q = (q + (k == KUP ? n - 1 : 1)) % n;
		else { q += k == KX ? -6 : 6; if (q < 0) q = 0; if (q >= n) q = n - 1; }
		mv = q + (q >= gap);
		mdN = 0;
		mShow();
	} else if (k <= K9) {
		if (ms - at > 2000) mdN = 0;
		at = ms;
		if (mi == M_SAVE) { md = mdN ? md * 10 + k : k; mdN = (mdN + 1) % 3; if (md >= 1 && md <= NCH) mv = md - 1; }
		else if (mi == M_RXT || mi == M_TXT) {
			if (mdN > 3) mdN = 0;
			t[mdN++] = '0' + k;
			if (!(q = toneTyped(t, mdN))) { t[0] = '0' + k; mdN = 1; q = toneTyped(t, 1); }
			if (q) mv = q;
		} else if (mi == M_SQL) mv = k;
	} else if (k == KEXIT) { editing = false; mv = mvWas; mShow(); }
	else if (k == KMENU) {
		if (mi == M_CZONE) { mPut(mi, mv + 1); return; }	/* the next one can follow */
		if (mi == M_ZONE && mv && !zCount[mv]) { say("Zone is empty"); return; }
		editing = false;
		if (mi == M_SAVE || (mi == M_DEL && mv)) menuOn = false;
		if (mv != mvWas || mi == M_SAVE) mPut(mi, mv);
	}
}
static SMALL void menuKey(int k)
{
	static int l;
	static u32 at;
	redraw = true;
	if (editing) mPick(k);
	else if (k <= K9) {	/* the number of a setting */
		if (ms - at > 2000) l = 0;
		at = ms;
		l = l * 10 + k;
		if (l > M_N) l = k;
		if (l) mGo(l - 1);
	} else if (!mIn) {
		if (k == KUP || k == KDOWN) mg = (mg + (k == KUP ? G_N - 1 : 1)) % G_N;
		else if (k == KMENU) { int p = mPos(); mIn = true; if (p < gAt[mg] || p >= gAt[mg + 1]) mi = mOrd[gAt[mg]]; }
		else if (k == KAB) { set.side ^= 1; touchSet(); applySide(); }
		else if (k == KEXIT) menuOn = false;
	} else {
		int a = gAt[mg], n = gAt[mg + 1] - a, q = mPos() - a;
		if (k == KUP || k == KDOWN) mi = mOrd[a + (q + (k == KUP ? n - 1 : 1)) % n];
		else if (k == KX || k == KAB) { q += k == KX ? -5 : 5; mi = mOrd[a + (q < 0 ? 0 : q >= n ? n - 1 : q)]; }
		else if (k == KEXIT) mIn = false;
		else if (k != KMENU || mi == M_ABOUT) return;
		else if (chOnly(mi)) say("Only for channels");
		else if (mi == M_RECS || mi == M_NAME) { menuOn = false; openPage(mi == M_RECS ? P_REC : P_NAME); }
		else if (mOnOff(mi)) mPut(mi, !mGet(mi));
		else {
			if (setDirty) setSave();
			if (mi == M_ZONE) zoneCount();
			editing = true;
			mdN = 0;
			mv = mvWas = mGet(mi);
		}
	}
	if (setDirty && !editing) setSave();	/* so it is kept when the radio is switched off now */
}

/* ================= pages: lists and tools ================= */
#define TUNED(p) ((p) == P_WX || (p) == P_COPY)	/* pages that use the receiver themselves */
static int li;			/* selected line or channel */
static struct { u32 f, at; u16 ch; } heard[7];
static u8 heardN;
static bool wxOnly, wxAlert;	/* weather: silent until an alert; an alert is on */
static u8 wxTone;
static const u16 wxF[7] = { 55000, 40000, 47500, 42500, 45000, 50000, 52500 };	/* WX1 to WX7: 162 MHz and these 10 Hz */
static struct { u8 state, hits, pins; u32 f, at; u16 tone, last; } cp;	/* frequency copy: 0 looking, 1 tone, 2 done */
static char nm[13];
static u8 nmAt, nmKey, nmN;
static u32 nmMs;

static void zoneCount(void)
{
	Chan k;
	memset(zCount, 0, sizeof zCount);
	for (int n = 0; n < NCH; n++) { if (chRead(n, &k, 0)) { zCount[0]++; if (k.zone) zCount[k.zone & 15]++; if (k.zone >> 4) zCount[k.zone >> 4]++; } feed(); }
}
static int zoneStep(int z, int d) { do z = (z + d + NZONE + 1) % (NZONE + 1); while (z && !zCount[z]); return z; }
#define ROWH (page == P_ZONE ? LINEH : 13)
static void row(int i, bool sel, const char *l, const char *r)	/* one of seven lines in the smaller letters */
{
	int y = LISTY + i * ROWH;
	if (sel) setBg(y, ROWH, T_SEL); else pageBg();
	box(0, y, 160, ROWH);
	if (sel) fill(0, y, 3, ROWH, th[T_ACC]);
	u16 c = sel ? th[T_INK] : th[T_NAME];
	text(&FS, 7, y + 1, l, c, c);
	c = sel ? th[T_INK] : mix(bgAt(y + 6), th[T_INK], 3, 4);
	text(&FS, 155 - width(&FS, r), y + 1, r, c, c);
}
static void leavePage(bool tune)
{
	int p = page;
	page = 0;
	wxAlert = false;
	redraw = true;
	if (p == P_FM) fmStop();
	if (p == P_REC) playStop();
	if (TUNED(p)) {
		rfWrite(0x32, 0x0244);
		monitor = false;
		loadSide(set.side);
		if (tune) rfRx(set.side);
	}
}

#define NQUICK H_HELD
static const char *const hName[] = { "Side 1", "Side 2", "#", "Yellow right", "EXIT", "Yellow left" };

static s32 listStep(s32 n, int d)	/* the next used channel, or -1 */
{
	Chan k;
	for (n += d; n >= 0 && n < NCH; n += d) { if (chRead(n, &k, 0) && inZone(&k, set.side)) return n; feed(); }
	return -1;
}

/* ---- weather ---- */
static void wxTune(int n)
{
	int s = set.side;
	set.wx = n;
	cur[s] = (Chan){ 16200000 + wxF[n], 16200000 + wxF[n], 0xFFFF, 0xFFFF, 1, 1, 0, 0, 1 };
	rfRx(s);
	rfWrite(0x51, 0x9440);	/* the chip listens for the 1050 Hz alert tone: a quarter of it is set */
	rfWrite(0x07, 5420);
	wxTone = 0;
	redraw = true;
}
static bool wxHear(void)	/* call every 10 ms: the tone is there without a break */
{
	u16 v = rfRead(0x0C);
	wxTone = (v & 2) && (v >> 10 & 1) ? wxTone + 1 : 0;
	return wxTone >= 30;
}
static int wxBest(void)
{
	int b = 0;
	u16 top = 0;
	for (int i = 0; i < 7; i++) {
		wxTune(i);
		wait(40);
		u16 v = rfRead(0x67) & 0x1FF;
		if (v > top) { top = v; b = i; }
	}
	return b;
}

/* ---- FM broadcast ----
 * The chip has its own receiver. The radio goes on listening to its channels: a call stops the music, and it comes back
 * half a second after the call. The steps and values are the factory's. */
static u8 fmBars;
/* 40 stations with names, behind the names of the zones */
#define NFM 40
#define FMST (ZONES + 128)
static struct { u16 f; char name[10]; } fst[NFM];
static bool fmList;	/* UP and DOWN go through the stations */
static u8 fmAt;
static bool fmHas(int i) { return fst[i].f >= 875 && fst[i].f <= 1080; }
static void fmSave(void) { sfUpdate(FMST, fst, sizeof fst); }
static void fmName(int i, const char *s)	/* a name, or "Station 7" */
{
	char b[16] = "Station ";
	if (*s) str(b, s); else num(b + 8, i + 1, 1);
	memset(fst[i].name, ' ', 10);
	for (int n = 0; n < 10 && b[n]; n++) fst[i].name[n] = b[n];
}
static void fmLoad(void)
{
	sfRead(FMST, fst, sizeof fst);
	if (set.rev > 3) return;
	for (int i = 0; i < 10; i++) if (set.fmP[i] && !fmHas(i)) {	/* the ten presets of older versions */
		fmName(i, "");
		fst[i].f = set.fmP[i];
	}
	fmSave();
	set.rev = 4;
	setDirty = 1;
}
/* Once, with v1.9: the buttons and settings that are the same on all MIKA and KITSUNE radios. The theme, the zone, the squelch, the direction of
 * the knob and the pad, and the recorder stay as they were chosen */
static void unify(void)
{
	if (set.rev == 5) { set.rev = 6; setDirty = 1; }	/* the lamp while scanning: tells the CPS that it is there */
	if (set.rev == 6) {	/* the startup beep has its own setting; up to v2.1 it went with the key beep, so who had that off stays without */
		set.rev = 7;
		if (!set.v[S_BEEP]) SV(S_SDARK) |= 2;
		setDirty = 1;
	}
	if (set.rev == 7) { set.rev = 8; setDirty = 1; }	/* "Allow" is in the menu: tells the CPS that the numbers behind it are one higher */
	if (set.rev == 8) { set.rev = 9; setDirty = 1; }	/* a channel can be in two zones: tells the CPS */
	if (set.rev < 10) set.zoneB = set.v[S_ZONE];	/* up to v2.7 there was one zone for both sides */
	if (set.rev == 9) { set.rev = 10; setDirty = 1; }
	if (set.rev == 10) { set.rev = 11; if (set.v[S_VIB]) set.v[S_VIB] = 2; setDirty = 1; }	/* it was on or off, 0.3 seconds */
	if (set.rev > 4) return;
	u8 keep[] = { S_THEME, S_UD, S_KNOB, S_ZONE, S_SQL }, was[5];
	for (int i = 0; i < 5; i++) was[i] = set.v[keep[i]];
	memcpy(set.v, setDef, S_N);
	for (int i = 0; i < 5; i++) set.v[keep[i]] = was[i];
	memcpy(set.k, keyDef, H_N);
	SV(S_VOX) = 0;
	set.rev = 11;
	setDirty = 1;
}
static int fmFind(void) { for (int i = 0; i < NFM; i++) if (fst[i].f == set.fm) return i; return -1; }
static bool fmNext(int d)	/* the next station of the list */
{
	int i = fmAt;
	for (int n = 0; n < NFM; n++) { i = (i + d + NFM) % NFM; if (fmHas(i)) { fmAt = i; return true; } }
	return false;
}
static void fmStop(void)
{
	if (!fmPlay) return;
	LO(AMP);
	fmWrite(2, 0);	/* asleep */
	fmPlay = false;
	rfPins(pinsNow);
}
/* RDS: the chip decodes it, 11 groups of four words a second. It doesn't tell which of the last two words are damaged,
 * so a letter is shown when it first comes, and changed only when another one has come twice. */
static struct { u16 pi, last[4]; u8 sure, pty, ptyT, ab, abT; char ps[9], psT[8], psL[8]; u8 seg, names; char rt[65], rtT[64]; } rds;
#define LOCKED (rds.sure >= 6)	/* the same station number again and again: this is a station, not noise */
static struct { u16 w[4]; u8 e; } rq[4];
static u8 rqIn, rqOut;
static void rdsClear(void) { memset(&rds, 0, sizeof rds); rds.ab = rds.abT = rds.pty = rds.ptyT = 255; rqOut = rqIn; }
/* Fetches a group when the chip says that it has a complete one, also while the screen is being drawn */
static void rdsPoll(void)
{
	static bool was;
	static u32 at, got;
	if (!fmPlay || ms - at < 8) return;
	at = ms;
	bool now = fmRead(10) >> 15;
	if (!now) { was = false; return; }
	if (was && ms - got < 80) return;	/* had this one */
	was = true;
	got = ms;
	u8 n = rqIn & 3;
	for (int i = 0; i < 4; i++) rq[n].w[i] = fmRead(12 + i);
	rq[n].e = fmRead(11) & 15;
	for (int i = 0; i < 4; i++) if (fmRead(12 + i) != rq[n].w[i]) return;	/* changing just now */
	if ((u8)(rqIn - rqOut) < 4) rqIn++;
}
static void rdsPut(char *now, char *was, int i, u8 c, bool good)
{
	if (c == 13) {	/* the text ends here */
		if (was[i] == 13 && now[i]) { now[i] = 0; redraw = true; }
		was[i] = 13;
		return;
	}
	if (c < 32 || c > 126) c = ' ';
	if ((was[i] == c || (good && !now[i])) && now[i] != c) { now[i] = c; redraw = true; }
	was[i] = c;
}
static void rdsName(int i, u16 v)	/* the name comes in four parts and is shown as a whole: many stations change it all the time */
{
	if (!i) { rds.seg = 0; }
	if (rds.seg != i) { rds.seg = 9; return; }	/* one was missed: wait for the next beginning */
	for (int k = 0; k < 2; k++) { u8 c = v >> (8 - 8 * k); rds.psT[i * 2 + k] = c < 32 || c > 126 ? ' ' : c; }
	if (++rds.seg < 4) return;
	if (!memcmp(rds.psT, rds.psL, 8) && memcmp(rds.ps, rds.psT, 8)) {
		memcpy(rds.ps, rds.psT, 8);
		if (rds.names < 9) rds.names++;
		redraw = true;
	}
	memcpy(rds.psL, rds.psT, 8);
}
static void rdsTask(void)
{
	rdsPoll();
	if (rqOut == rqIn) return;
	u16 *w = rq[rqOut & 3].w;
	u8 e = rq[rqOut & 3].e;
	rqOut++;
	if ((e & 3) > 1 || e > 7) return;	/* first two words: more than a few repaired bits */
	if (!memcmp(w, rds.last, 8)) return;	/* nothing new */
	memcpy(rds.last, w, 8);
	/* Without RDS, or with a weak signal, the chip finds groups in the noise. Their station number is another one every time */
	bool was = LOCKED;
	if (w[0] == rds.pi && w[0]) { if (rds.sure < 20) rds.sure += 2; }
	else {
		if (rds.sure) rds.sure--;
		if (was && !rds.sure) redraw = true;
		if (!rds.sure) { u16 l = w[0]; rdsClear(); rds.pi = l; rds.sure = 2; }
		return;
	}
	if (!LOCKED) return;
	if (!was) redraw = true;
	u8 pty = w[1] >> 5 & 31;
	if (pty == rds.ptyT && pty != rds.pty) { rds.pty = pty; redraw = true; }
	rds.ptyT = pty;
	int g = w[1] >> 11;	/* group and version */
	if (g < 2) rdsName(w[1] & 3, w[3]);
	else if (g == 4 || g == 5) {
		u8 ab = w[1] >> 4 & 1, t = rds.abT;
		rds.abT = ab;
		if (ab != rds.ab) {
			if (ab != t) return;	/* a new text, when it comes twice */
			rds.ab = ab; memset(rds.rt, 0, 65); memset(rds.rtT, 0, 64); redraw = true;
		}
		if (g == 4) for (int i = 0; i < 4; i++) rdsPut(rds.rt, rds.rtT, (w[1] & 15) * 4 + i, w[2 + i / 2] >> (i & 1 ? 0 : 8), !e);
		else for (int i = 0; i < 2; i++) rdsPut(rds.rt, rds.rtT, (w[1] & 15) * 2 + i, w[3] >> (8 - 8 * i), !e);
	}
}
static void rdsCall(char *p)	/* US call letters from the station's number */
{
	u32 n = rds.pi;
	*p = 0;
	if (!LOCKED) return;
	if (n >> 8 == 0xAF) n = (n & 0xFF) << 8;
	else if (n >> 12 == 0xA) n = (n & 0xF00) << 4 | (n & 0xFF);
	if (n < 0x1000 || n > 39247) return;
	*p++ = n < 21672 ? 'K' : 'W';
	n -= n < 21672 ? 4096 : 21672;
	*p++ = 'A' + n / 676;
	*p++ = 'A' + n / 26 % 26;
	*p++ = 'A' + n % 26;
	*p = 0;
}
static void fmTune(int f)
{
	set.fm = f;
	rdsClear();
	fmWrite(3, (f - 870) << 6 | 0x10);
	fmBars = 0;
	redraw = true;
}
static bool fmStart(void)
{
	fmPlay = true;
	rfPins(pinsNow);
	wait(50);
	bool ok = fmWrite(2, 2);	/* reset */
	wait(10);
	fmWrite(2, 0xC069);	/* the factory's value, and RDS */
	fmWrite(4, 0x0400);
	fmWrite(5, 0x86AD);
	fmWrite(6, 0x8000);
	fmWrite(7, 0x5F1A);
	fmTune(set.fm);
	if (ok) HI(AMP); else fmStop();
	return ok;
}
static void fmTask(void)	/* signal strength, twice a second */
{
	static u32 at;
	if (fmPlay) rdsTask();
	if (!fmPlay || ms - at < 500) return;
	at = ms;
	int v = fmRead(11) >> 9, n = v < 15 ? 0 : (v - 10) / 5;
	if (n > 9) n = 9;
	if (n != fmBars) { fmBars = n; redraw = true; }
}
static void fmSeek(int d)	/* the chip looks for the next station */
{
	if (!fmPlay) return;
	say("Seeking...");
	redraw = true;
	u16 v = 0;
	u32 t = ms;
	u8 k = keyNow;	/* held down to start it */
	fmList = false;
	fmWrite(2, 0xC169 | (d > 0 ? 0x200 : 0));
	do { wait(40); v = fmRead(10); if (keyNow == KNONE) k = KNONE; } while (!(v & 0x4000) && ms - t < 6000 && keyNow == k);
	fmWrite(2, 0xC069);
	int f = 870 + (v & 0x3FF);
	if (f < 875 || f > 1080) f = set.fm;
	fmTune(f);
	note = 0;
	if (v & 0x2000) say("No station found");
}
/* The keys are the same on all MIKA and KITSUNE radios: UP and DOWN 0.1 MHz or the next station of the list, held: look for a
 * station; * the next one up; # list or frequency; MENU saves the station or takes it out; digits a frequency */
static void fmKey(int k, int d)
{
	int i = fmFind();
	if (d || k == KAB || k == KX) {	/* the yellow keys go through the list too */
		if (d && !fmList) fmTune((set.fm - 875 + d + 206) % 206 + 875);
		else {
			if (i >= 0) fmAt = i;
			if (fmNext(k == KX || d < 0 ? -1 : 1)) fmTune(fst[fmAt].f); else say("MENU saves a station");
		}
	} else if (k == KSTAR) fmSeek(1);
	else if (k == KHASH) {
		fmList = !fmList;
		if (fmList && i < 0) {
			fmAt = NFM - 1;
			if (fmNext(1)) fmTune(fst[fmAt].f); else { fmList = false; say("MENU saves a station"); }
		}
	} else if (k == KMENU) {
		if (i >= 0) { memset(&fst[i], 0xFF, sizeof fst[0]); fmAt = i; fmList = false; say("Station removed"); }
		else {
			for (i = 0; i < NFM && fmHas(i); ) i++;
			if (i == NFM) { say("The list is full"); return; }
			char c[12] = "";
			if (LOCKED) rdsCall(c);	/* its call letters, when it sends them */
			fmName(i, c);
			fst[i].f = set.fm;
			say("Station saved");
		}
		fmSave();
	} else if (k <= K9) {
		if (typedN > 3) typedN = 0;
		typed[typedN++] = '0' + k; typedAt = ms;
		if (typedN == (typed[0] == '1' ? 4 : 3)) {
			int f = 0;
			for (i = 0; i < typedN; i++) f = f * 10 + typed[i] - '0';
			typedN = 0;
			fmList = false;
			if (f < 875 || f > 1080) say("87.5 to 108 MHz"); else fmTune(f);
		}
	}
	touchSet();
}

/* ---- frequency copy ---- */
static void cpStart(void)
{
	memset(&cp, 0, sizeof cp);
	cp.tone = 0xFFFF;
	mute();
	cur[set.side] = (Chan){ 14652000, 14652000, 0xFFFF, 0xFFFF, 1, 1, 0, 1, 0 };
	rfRx(set.side);
	rfPins(0x32);
	rfWrite(0x32, 0x0245);
	redraw = true;
}
static u16 dcsOf(u32 w)	/* the chip gives 23 bits from anywhere in the word */
{
	for (int i = 0; i < 23; i++) {
		if ((w >> 9 & 7) == 4 && golay(w & 0x1FF) == w) for (int j = 0; j < ND; j++) if (dcs[j] == (w & 0x1FF)) return 0x2800 | dcs[j];
		w = w >> 1 | (w & 1) << 22;
	}
	return 0xFFFF;
}
static u16 near(u32 f)	/* CTCSS tone, or none */
{
	for (int i = 0; i < NC; i++) if (f + 7 >= ctcss[i] && f <= ctcss[i] + 7u) return ctcss[i];
	return 0xFFFF;
}
static u32 cpRound(u32 f)	/* to 2.5 or 6.25 kHz, whichever is nearer */
{
	u32 a = (f + 125) / 250 * 250, b = (f + 312) / 625 * 625, x = f > a ? f - a : a - f, y = f > b ? f - b : b - f;
	return y < x ? b : a;
}
static u16 cpRssi(u32 f) { u32 m = 0; rfFreq(f); rfPins(f < 30000000 ? 0x22 : 0x12); rfWrite(0x30, 0); rfWrite(0x30, 0xBDF1); wait(25); for (int i = 0; i < 4; i++) { m += rfRead(0x67) & 0x1FF; wait(3); } return m / 4; }
static void cpTone(void)
{
	Chan *k = &cur[set.side];
	k->rx = k->tx = cp.f;
	rfRx(set.side);
	rfWrite(0x51, 0x0300);
	rfWrite(0x30, 0);
	rfWrite(0x30, 0xBDF1);
	cp.state = 1; cp.hits = 0; cp.last = 0xFFFF; cp.at = ms;
	redraw = true;
}
static void cpTask(void)	/* every 10 ms */
{
	if (cp.state == 0) {
		u16 h = rfRead(0x0D);
		if (h & 0x8000) return;
		u32 f = (u32)(h & 0x7FF) << 16 | rfRead(0x0E), d = f > cp.f ? f - cp.f : cp.f - f;
		cp.hits = d < 100 && tunes(f) ? cp.hits + 1 : 0;
		cp.f = f;
		rfWrite(0x32, 0x0244);
		if (cp.hits >= 3) {
			if (f >= 27200000 && f < 34800000 && cpRssi(f / 2) >= cpRssi(f) + 4) cp.f = f / 2;	/* it was the harmonic */
			cp.f = cpRound(cp.f);
			beep(1200, 60);
			cpTone();
			return;
		}
		if (!cp.hits) { cp.pins = (cp.pins + 1) % 3; rfPins(cp.pins == 0 ? 0x32 : cp.pins == 1 ? 0x22 : 0x12); }
		rfWrite(0x32, 0x0245);
	} else if (cp.state == 1) {
		u16 v = rfRead(0x69), t = 0xFFFF;
		if (!(v & 0x8000)) t = dcsOf((u32)(v & 0xFFF) << 12 | (rfRead(0x6A) & 0xFFF));
		if (t == 0xFFFF && !((v = rfRead(0x68)) & 0x8000)) t = near((v & 0x1FFF) * 4843u / 10000);
		if (t != 0xFFFF && ms - cp.at > 150) {
			cp.hits = t == cp.last ? cp.hits + 1 : 0;
			cp.last = t;
			if (cp.hits >= 5) cp.tone = t;
		}
		if (cp.tone != 0xFFFF || ms - cp.at > 3000) {
			cp.state = 2;
			cur[set.side].rxt = cur[set.side].txt = cp.tone;
			beep(1500, 100);
			rfRx(set.side);
			redraw = true;
		}
	}
}

/* ---- last heard ---- */
static void hear(void)
{
	int s = act, n = 0;
	u16 c = set.mr[s] ? set.ch[s] : 0xFFFF;
	u32 f = cur[s].rx;
	while (n < heardN && !(heard[n].f == f && heard[n].ch == c)) n++;
	if (n == heardN) { if (heardN < 7) heardN++; else n = 6; }
	for (; n; n--) heard[n] = heard[n - 1];
	heard[0].f = f; heard[0].ch = c; heard[0].at = ms;
}

/* ---- pictures ---- */
/* The lists are put into these lines first. Then they are drawn in memory like all the rest, so nothing flickers. */
static struct { char l[18], r[13]; u8 how; } rw[7];	/* left, right; how: 0 empty, 1, 2 chosen, 4 there is a mark, 8 marked */
static char lHead[16], lRight[10];
static const char *lFoot, *lMsg;	/* lMsg: said when there is nothing in the list */
#define LISTS(p) ((p) == P_QUICK || (p) == P_LIST || (p) == P_HEARD || (p) == P_ZONE || (p) == P_REC)
#define ROWS (page == P_ZONE ? 6 : 7)
static SMALL void listFill(void)
{
	char *p;
	Chan k;
	memset(rw, 0, sizeof rw);
	lRight[0] = 0;
	lMsg = 0;
	switch (page) {
	case P_QUICK:
		str(lHead, "HOLD A KEY FOR");
		for (int i = 0; i < 7; i++) {
			int n = (li < 3 ? 0 : li > NQUICK - 4 ? NQUICK - 7 : li - 3) + i;
			str(rw[i].l, keyActs[set.k[n]]);
			if (n < 10) num(rw[i].r, n, 1); else str(rw[i].r, hName[n - 10]);
			rw[i].how = 1 + (n == li);
		}
		lFoot = "MENU start   EXIT back";
		break;
	case P_LIST: {
		s32 top = li, q;
		int above = 0;
		while (above < 3 && (q = listStep(top, -1)) >= 0) { top = q; above++; }
		p = num(lRight, li + 1, 1); *p++ = '/'; num(p, NCH, 1);
		if (typedN) { for (int i = 0; i < typedN; i++) lRight[i] = typed[i]; lRight[typedN] = '_'; lRight[typedN + 1] = 0; }
		if (ZN(set.side)) zoneName(lHead, ZN(set.side)); else str(lHead, "CHANNELS");
		for (int i = 0; i < 7 && top >= 0 && chRead(top, &k, rw[i].l + 4); i++) {
			num(rw[i].l, top + 1, 3)[0] = k.scan ? ' ' : '-';
			freq(rw[i].r, k.rx, 3);
			rw[i].how = 1 + (top == li);
			top = listStep(top, 1);
		}
		lFoot = "MENU go   * scan on/off";
		break; }
	case P_HEARD:
		str(lHead, "LAST HEARD");
		if (!heardN) lMsg = "Nothing yet";
		for (int i = 0; i < heardN; i++) {
			p = rw[i].l;
			if (heard[i].ch != 0xFFFF && chRead(heard[i].ch, &k, p + 4)) num(p, heard[i].ch + 1, 3)[0] = ' '; else freq(p, heard[i].f, 4);
			u32 t = (ms - heard[i].at) / 1000;
			str(num(rw[i].r, t < 60 ? t : t < 3600 ? t / 60 : t / 3600, 1), t < 60 ? " s ago" : t < 3600 ? " min ago" : " h ago");
			rw[i].how = 1 + (i == li);
		}
		lFoot = "MENU go   EXIT back";
		break;
	case P_ZONE: {	/* all channels first, then the zones that have some */
		u8 z[NZONE + 1], n = 0, at = 0;
		for (int i = 0; i <= NZONE; i++) if (!i || zCount[i]) { if (i == li) at = n; z[n++] = i; }
		str(lHead, set.side ? "ZONE B" : "ZONE A");
		if (n == 1) lMsg = "Make zones in the CPS";
		int top = at < 3 || n < 7 ? 0 : at > n - 4 ? n - 6 : at - 2;
		for (int i = 0; i < 6 && top + i < n; i++) {
			int q = z[top + i];
			zoneName(rw[i].l, q);
			num(rw[i].r, zCount[q], 1);
			rw[i].how = 1 + (q == li) + (q == ZN(set.side) ? 12 : 4);
		}
		lFoot = "MENU choose   EXIT back";
		break; }
	case P_REC: {	/* the newest first */
		u16 at[7];
		int top = li < 4 || recN < 8 ? 0 : li > recN - 4 ? recN - 7 : li - 3;
		recN = recList(top, at, 7);
		if (li >= recN) li = recN ? recN - 1 : 0;
		p = num(lRight, li + 1, 1); *p++ = '/'; num(p, recN, 1);
		str(lHead, "RECORDINGS");
		for (int i = 0; i < 7 && top + i < recN; i++) {
			Rec h;
			recRead(at[i], &h);
			memcpy(rw[i].l, h.name, 12);
			if (!h.name[0]) freq(rw[i].l, h.f, 4);
			u32 t = recSecs(at[i]);
			p = rw[i].r;
			if (playing && top + i == li) { t = (ms - playAt) / 1000; p = str(p, "> "); }
			p = num(p, t / 60, 1); *p++ = ':'; num(p, t % 60, 2);
			rw[i].how = 1 + (top + i == li);
		}
		lFoot = playing ? "MENU stop   EXIT back" : "MENU play  * delete  EXIT back";
		break; }
	}
}
static SMALL void listBody(int x)
{
	(void)x;
	int h = ROWH, n = ROWS;
	head(lHead, lRight);
	pageBg(); box(0, HEAD, 160, LISTY - HEAD);
	for (int i = 0; i < n; i++) {
		int y = LISTY + i * h, w = rw[i].how;
		if (!w) { pageBg(); box(0, y, 160, h); }
		else if (h == LINEH) line(y, (w & 3) == 2, rw[i].l, rw[i].r, w & 8 ? 2 : 1);
		else row(i, w == 2, rw[i].l, rw[i].r);
	}
	pageBg(); box(0, LISTY + n * h, 160, FOOT - LISTY - n * h);
	if (lMsg) text(&FS, 80 - width(&FS, lMsg) / 2, 54, lMsg, th[T_NAME], th[T_NAME]);
	foot(lFoot);
	if (note) drawNote();
}
static u16 rwSum[7];	/* what is on the screen */
static void listDraw(bool all)	/* everything, or only the lines that say something else now, such as a time */
{
	listFill();
	if (all) banded(listBody, 0, 0, 128);
	for (int i = 0; i < ROWS; i++) {
		u16 q = sum16((u8 *)&rw[i], sizeof rw[i]);
		if (q != rwSum[i] && !all) banded(listBody, 0, LISTY + i * ROWH, ROWH);
		rwSum[i] = q;
	}
}
static SMALL void pageBody(int arg)
{
	(void)arg;
	char b[40], c[24], *p;
	switch (page) {
	case P_WX: {
		head("WEATHER", wxOnly ? "ALERT ONLY" : "");
		setBg(HEAD, 128 - HEAD, wxAlert ? T_SEL : T_UP);
		box(0, HEAD, 160, 128 - HEAD);
		b[0] = 'W'; b[1] = 'X'; b[2] = '1' + set.wx; b[3] = 0;
		text(&FM, 14, 24, b, th[T_ACC], th[T_ACC]);
		if (wxAlert) text(&FM, 60, 24, "ALERT!", RED, RED);
		freq(b, 16200000 + wxF[set.wx], 3);
		text(&FB, 14, 45, b, rxOpen ? GREEN : th[T_DIG + 1], rxOpen ? GREEN : th[T_DIG]);
		text(&FS, 118, 51, "MHz", th[T_INK], th[T_INK]);
		const char *l1 = wxAlert ? "Weather alert. Stay on," : wxOnly ? "Silent until an alert" : "NOAA weather radio";
		text(&FS, 14, 84, l1, th[T_NAME], th[T_NAME]);
		if (wxAlert) text(&FS, 14, 96, "the message comes now.", th[T_NAME], th[T_NAME]);
		text(&FS, 14, FOOT + 1, "* alert only   EXIT back", th[T_INK], th[T_INK]);
		break; }
	case P_FM: {
		int i;
		const int st = fmFind();
		char t[32];
		b[0] = 0;
		if (st >= 0) { memcpy(b, fst[st].name, 10); b[10] = 0; for (int n = 0; n < 10; n++) if (b[n] < 32 || b[n] > 126) b[n] = 0; }
		t[0] = 0;
		if (fmList) {	/* which of the stored stations, at the top right as on all radios */
			int at = 0, all = 0;
			for (int n = 0; n < NFM; n++) if (fmHas(n)) { all++; at += n <= st; }
			p = num(t, at, 1); *p++ = '/'; num(p, all, 1);
		}
		head("FM RADIO", t);
		setBg(HEAD, 128 - HEAD, T_UP);
		box(0, HEAD, 160, 128 - HEAD);
		if (b[0]) text(&FM, 80 - width(&FM, b) / 2, 45, b, th[T_ACC], th[T_ACC]);	/* its name, under the frequency */
		if (typedN) { for (i = 0; i < typedN; i++) b[i] = typed[i]; b[i] = '_'; b[i + 1] = 0; }
		else { p = num(b, set.fm / 10, 1); *p++ = '.'; num(p, set.fm % 10, 1); }
		text(&FB, 14, 24, b, GREEN, GREEN);
		text(&FS, 104, 30, "MHz", th[T_INK], th[T_INK]);
		if (fmPlay) for (i = 0; i < 9; i++) fill(130 + i * 3, 40 - i, 2, 2 + i, i < fmBars ? GREEN : th[T_NAME]);
		for (i = 0; i < 21; i++) fill(16 + i * 129 / 20, 64 - (i % 5 == 2 ? 3 : 0), 1, i % 5 == 2 ? 6 : 3, th[T_NAME]);	/* the dial, 88 to 108 */
		fill(14, 67, 132, 1, th[T_NAME]);
		fill(14 + (set.fm - 875) * 129 / 205, 60, 3, 10, th[T_ACC]);
		bool any = false;
		for (i = 0; i < 8; i++) { b[i] = rds.ps[i] ? rds.ps[i] : ' '; if (b[i] != ' ') any = true; }
		b[8] = 0;
		rdsCall(c);
		if (!fmPlay) text(&FS, 14, 73, audio ? "A call is coming in" : "...", th[T_ACC], th[T_ACC]);
		else if (any || c[0]) {
			if (rds.names > 1 && rds.rt[0] && c[0]) any = false;	/* pieces of the text instead of a name: the call letters are the better one */
			text(&FS, 14, 73, any ? b : c, th[T_INK], th[T_INK]);
			if (any) text(&FS, 146 - width(&FS, c), 73, c, th[T_ACC], th[T_ACC]);
		}
		if (rds.rt[0] && fmPlay) {	/* the text, broken between words */
			const char *q = rds.rt;
			for (int y = 86; y < 110 && *q; y += 12) {
				int n = 0, cut = 0;
				while (*q == ' ') q++;
				while (q[n] && n < 39) {
					b[n] = q[n];
					b[n + 1] = 0;
					if (width(&FS, b) > 134) break;
					n++;
					if (!q[n] || q[n] == ' ') cut = n;
				}
				if (!cut) cut = n;
				b[cut] = 0;
				text(&FS, 14, y, b, th[T_NAME], th[T_NAME]);
				q += cut;
			}
		} else {
			static const char *const pt[32] = { "", "News", "Information", "Sports", "Talk", "Rock", "Classic Rock", "Adult Hits", "Soft Rock", "Top 40", "Country", "Oldies", "Soft", "Nostalgia", "Jazz", "Classical", "Rhythm and Blues", "Soft R&B", "Foreign Language", "Religious Music", "Religious Talk", "Personality", "Public", "College", "Spanish Talk", "Spanish Music", "Hip Hop", "", "", "Weather", "Emergency Test", "EMERGENCY" };
			if (rds.pty < 32 && fmPlay) text(&FS, 14, 86, pt[rds.pty], th[T_ACC], th[T_ACC]);
			text(&FS, 14, 99, "Hold UP or DOWN: seek", th[T_NAME], th[T_NAME]);
		}
		p = str(t, fmList ? "# freq   * seek   MENU " : "# list   * seek   MENU ");
		str(p, st < 0 ? "save" : "remove");
		text(&FS, 9, FOOT + 1, t, th[T_INK], th[T_INK]);
		break; }
	case P_COPY:
		head("COPY FREQUENCY", "");
		setBg(HEAD, 128 - HEAD, T_UP);
		box(0, HEAD, 160, 128 - HEAD);
		if (!cp.state) {
			text(&FM, 14, 36, "Listening...", th[T_ACC], th[T_ACC]);
			text(&FS, 14, 62, "Hold the other radio close", th[T_NAME], th[T_NAME]);
			text(&FS, 14, 74, "and transmit with it.", th[T_NAME], th[T_NAME]);
			text(&FS, 14, FOOT + 1, "EXIT back", th[T_INK], th[T_INK]);
			break;
		}
		freq(b, cp.f, 5);
		text(&FB, 14, 33, b, GREEN, GREEN);
		if (cp.state == 1) text(&FM, 14, 62, "Finding the tone...", th[T_ACC], th[T_ACC]);
		else {
			p = str(b, cp.tone == 0xFFFF ? "No tone" : isDcs(cp.tone) ? "DCS " : "CTCSS ");
			if (cp.tone != 0xFFFF) { toneStr(p, cp.tone); if (*p == 'D') for (; *p; p++) *p = p[1]; }
			text(&FM, 14, 62, b, th[T_INK], th[T_INK]);
			text(&FS, 14, 90, "MENU use it   * save it", th[T_NAME], th[T_NAME]);
		}
		text(&FS, 14, FOOT + 1, "EXIT back   0 again", th[T_INK], th[T_INK]);
		break;
	case P_DTMF:
		head("DTMF CODE", "");
		setBg(HEAD, 128 - HEAD, T_UP);
		box(0, HEAD, 160, 128 - HEAD);
		p = str(b, set.dtmf);
		str(p, "_");
		{ int n = p - b; char *q = n > 11 ? b + n - 11 : b; text(&FM, 14, 40, q, th[T_DIG], th[T_DIG]); }
		text(&FS, 14, 70, "Type it, then hold PTT:", th[T_NAME], th[T_NAME]);
		text(&FS, 14, 82, "it is sent, then you speak", th[T_NAME], th[T_NAME]);
		text(&FS, 14, FOOT + 1, "DOWN delete   EXIT back", th[T_INK], th[T_INK]);
		break;
	case P_NAME:
		p = num(b, set.ch[set.side] + 1, 3);
		head("CHANNEL NAME", b);
		setBg(HEAD, 128 - HEAD, T_UP);
		box(0, HEAD, 160, 128 - HEAD);
		for (int i = 0, x = 12; i < 12; i++) {
			c[0] = nm[i]; c[1] = 0;
			fill(x, 52, 9, i == nmAt ? 2 : 1, i == nmAt ? th[T_ACC] : GRAY);
			if (nm[i] != ' ') text(&FM, x + (9 - width(&FM, c)) / 2, 35, c, i == nmAt ? th[T_ACC] : th[T_DIG], i == nmAt ? th[T_ACC] : th[T_DIG]);
			x += 11;
		}
		text(&FS, 12, 68, "0-9 letters, press again", th[T_NAME], th[T_NAME]);
		text(&FS, 12, 80, "for the next letter", th[T_NAME], th[T_NAME]);
		text(&FS, 12, 92, "UP/DOWN place   * delete", th[T_NAME], th[T_NAME]);
		text(&FS, 12, FOOT + 1, "MENU save   EXIT back", th[T_INK], th[T_INK]);
	}
	if (note) drawNote();
}
static void drawPage(void)
{
	if (LISTS(page)) listDraw(true); else banded(pageBody, 0, 0, 128);
	redraw = false;
}

/* ---- keys on the pages ---- */
static void goChannel(int n)
{
	int s = set.side;
	leavePage(false);
	set.mr[s] = 1; set.ch[s] = n;
	reverse = false;
	loadSide(s); touchSet(); applySide();
}
static void actKey(int a);
static SMALL void openPage(int p)
{
	int s = set.side;
	leavePage(true);
	scanning = monitor = reverse = false;
	typedN = 0;
	li = 0;
	page = p;
	if (p == P_ZONE) { zoneCount(); li = ZN(s); if (li && !zCount[li]) li = 0; }
	if (p == P_LIST) {
		Chan k;
		li = set.ch[s];
		if (!chRead(li, &k, 0)) { s32 q = listStep(li, 1); if (q < 0) q = listStep(li, -1); if (q < 0) { page = 0; say("No channels"); return; } li = q; }
		if (chRead(li, &k, 0) && !inZone(&k, s)) { s32 q = listStep(-1, 1); if (q < 0) { page = 0; say("Zone is empty"); return; } li = q; }
	} else if (p == P_WX) {
		say("Looking...");
		drawNote();
		int b = wxBest();
		note = 0;
		wxTune(b);
		wxOnly = false;
		touchSet();
	} else if (p == P_COPY) cpStart();
	else if (p == P_REC) { recStop(); recN = recList(0, 0, 0); if (!recN) { page = 0; say(recMax ? "No recordings yet" : "No room for it"); return; } }
	else if (p == P_NAME) {
		memset(nm, ' ', 12);
		for (int i = 0; i < 12 && name[s][i]; i++) nm[i] = name[s][i];
		nmAt = 0; nmKey = KNONE;
	}
	redraw = true;
}
static void nameKey(int k)
{
	static const char *const l[10] = { " 0", "-1./#+", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9" };
	if (k <= K9) {
		if (nmKey == k && ms - nmMs < 1000) nmN++;
		else { if (nmKey != KNONE && nmAt < 11) nmAt++; nmN = 0; }
		if (!l[k][nmN]) nmN = 0;
		nm[nmAt] = l[k][nmN];
		nmKey = k; nmMs = ms;
		return;
	}
	if (k == KUP && nmAt < 11) nmAt++;
	else if (k == KDOWN && nmAt) nmAt--;
	else if (k == KSTAR) { for (int i = nmAt; i < 11; i++) nm[i] = nm[i + 1]; nm[11] = ' '; if (nmAt && nm[nmAt] == ' ') nmAt--; }
	else if (k == KMENU) {
		int s = set.side, n = 12;
		while (n && nm[n - 1] == ' ') n--;
		nm[n] = 0;
		chWrite(set.ch[s], &cur[s], nm);
		leavePage(true);
		loadSide(0); loadSide(1);
		say("Saved");
		return;
	}
	nmKey = KNONE;
}
static SMALL void pageKey(int k)
{
	int s = set.side, d = k == KUP ? 1 : k == KDOWN ? -1 : 0;
	redraw = true;
	if (page == P_NAME) { if (k == KEXIT) leavePage(true); else nameKey(k); return; }
	if (page == P_DTMF && (k <= K9 || k == KSTAR || k == KHASH || k == KDOWN)) {
		int n = 0;
		while (set.dtmf[n]) n++;
		if (k == KDOWN) { if (n) set.dtmf[n - 1] = 0; }
		else if (n < 16) { set.dtmf[n] = k == KSTAR ? '*' : k == KHASH ? '#' : '0' + k; set.dtmf[n + 1] = 0; }
		touchSet();
		return;
	}
	if (k == KEXIT || k == KS1 || k == KS2) { leavePage(true); return; }
	if (k == KAB && !TUNED(page) && page != P_FM) { set.side ^= 1; touchSet(); applySide(); if (page == P_DTMF) return; if (page == P_ZONE) { li = ZN(set.side); return; } leavePage(true); return; }
	switch (page) {
	case P_REC: {
		u16 at;
		bool was = playing;
		playStop();
		if (d) li = (li + recN - d) % recN;
		else if (k == KMENU && !was) { recList(li, &at, 1); playStart(at); }
		else if (k == KSTAR) {
			recList(li, &at, 1);
			recDelete(at);
			recN = recList(0, 0, 0);
			if (li >= recN) li = recN - 1;
			if (!recN) { leavePage(true); say("No recordings left"); }
		}
		break; }
	case P_QUICK:
		if (d) li = (li + NQUICK - d) % NQUICK;
		else if (k == KMENU || k <= K9) {
			int a = set.k[k == KMENU ? li : k];
			leavePage(true);
			actKey(a);
		}
		break;
	case P_LIST:
		if (d) {
			s32 q = listStep(li, -d);
			if (q < 0) q = listStep(d < 0 ? -1 : NCH, -d);
			if (q >= 0) li = q;
			typedN = 0;
		} else if (k <= K9) {
			typed[typedN++] = '0' + k; typedAt = ms;
			if (typedN == 3) {
				u32 v = 0;
				Chan c;
				for (int i = 0; i < 3; i++) v = v * 10 + typed[i] - '0';
				typedN = 0;
				if (v < 1 || v > NCH || !chRead(v - 1, &c, 0)) say("Empty channel"); else li = v - 1;
			}
		} else if (k == KSTAR) {
			Chan c;
			char n[13];
			if (chRead(li, &c, n)) { c.scan ^= 1; chWrite(li, &c, n); if (set.mr[0] && set.ch[0] == li) cur[0].scan = c.scan; if (set.mr[1] && set.ch[1] == li) cur[1].scan = c.scan; }
		} else if (k == KMENU) goChannel(li);
		break;
	case P_HEARD:
		if (d) { if (heardN) li = (li + heardN - d) % heardN; }
		else if (k == KMENU && heardN) {
			if (heard[li].ch != 0xFFFF) { goChannel(heard[li].ch); break; }
			u32 f = heard[li].f;
			leavePage(false);
			set.vfo[s].rx = set.vfo[s].tx = f;
			set.vfo[s].rxt = set.vfo[s].txt = 0xFFFF;
			set.mr[s] = 0;
			loadSide(s); touchSet(); applySide();
		}
		break;
	case P_ZONE:
		if (d) li = zoneStep(li, -d);
		else if (k == KMENU || k <= K9) {
			static char zn[16];
			int z = k == KMENU ? li : k;
			if (z && !zCount[z]) { say("Zone is empty"); break; }
			leavePage(true);
			zoneSet(z);
			zn[0] = s ? 'B' : 'A'; zn[1] = ' ';
			zoneName(zn + 2, z);
			say(zn);
		}
		break;
	case P_WX:
		if (d) wxTune((set.wx + 7 + d) % 7);
		else if (k >= K1 && k <= K7) wxTune(k - 1);
		else if (k == KSTAR) { wxOnly = !wxOnly; wxAlert = false; wxTune(set.wx); }
		else if (k == KMENU) { wxAlert = false; wxTune(set.wx); }
		touchSet();
		break;
	case P_FM: fmKey(k, d); break;
	case P_COPY:
		if (k == K0) cpStart();
		else if (cp.state == 2 && k == KMENU) {
			set.vfo[s] = cur[s];
			set.mr[s] = 0;
			leavePage(true);
			touchSet();
		} else if (cp.state == 2 && k == KSTAR) {
			s32 n = chFree();
			char b[13];
			Chan c = cur[s];
			if (n < 0) { say("Memory is full"); break; }
			c.am = 0;
			if (!ham(c.tx) && !gmrs(c.tx)) c.ro = 1;
			freq(b, c.rx, 4);
			chWrite(n, &c, b);
			goChannel(n);
			say("Saved");
		}
	}
}

/* ================= keys ================= */
static bool lit = true;
static void lightSet(void) { static const u8 b[] = { 1, 3, 6, 10, 16 }, d[] = { 0, 1, 2, 3 }; lightDuty = dim ? d[set.v[S_DIM]] : lit ? b[set.v[S_BRIGHT]] : 0; }
static void light(void)
{
	keyAt = ms;
	if (dim) { dim = false; theme(); redraw = true; if (specOn) restart = true; }
	lit = true;
	lightSet();
}
static void lightOut(void)
{
	if (dim || !lit) return;
	if (set.v[S_DIM]) { dim = true; theme(); redraw = true; } else lit = false;
	lightSet();
}
static u16 heardCh;	/* scanning: where the last signal was */
static u32 heardF;
static int scanDir = 1;
static bool parked;	/* scanning, and staying on the signal it found */
static void scanHere(void)	/* the scan ends on the channel it is on */
{
	if (!scanning) return;
	scanning = parked = false;
	redraw = true;
	loadSide(set.side); touchSet(); applySide();
}
/* The lamp flashes while the radio scans; a signal has it for itself */
static void scanLamp(void)
{
	static bool was;
	bool now = scanning && !rxOpen && !audio && !txOn && !(SV(S_SDARK) & 1);
	if (now && (ms >> 7 & 1)) LO(LED_RX);
	else if (now || (was && !audio)) HI(LED_RX);
	was = now;
}
static void scanStop(void)	/* stay where the last signal was, not where the scan happens to be */
{
	int s = set.side;
	if (!scanning) return;
	scanning = parked = false;
	redraw = true;
	if (set.mr[s] ? set.ch[s] == heardCh : set.vfo[s].rx == heardF) return;
	if (set.mr[s]) set.ch[s] = heardCh;
	else { s32 o = (s32)(set.vfo[s].tx - set.vfo[s].rx); set.vfo[s].rx = heardF; set.vfo[s].tx = heardF + o; }
	loadSide(s); touchSet(); applySide();
}
static u32 autoTx(u32 f)	/* where US repeaters listen, by the ARRL band plan */
{
	if (!set.v[S_ARS]) return f;
	if ((f >= 14510000 && f < 14550000) || (f >= 14661000 && f < 14700000)) return f - 60000;
	if ((f >= 14600000 && f < 14640000) || (f >= 14700000 && f < 14740000)) return f + 60000;
	if (f >= 22385000 && f < 22500000) return f - 160000;
	if (f >= 44200000 && f < 44500000) return f + 500000;
	if (f >= 44700000 && f < 45000000) return f - 500000;
	return f;
}
static bool scanNext(int d)
{
	int s = set.side;
	if (!set.mr[s]) {
		u32 st = steps[set.v[S_STEP]];
		Chan *k = &set.vfo[s];
		s32 off = (s32)(k->tx - k->rx);
		k->rx = d > 0 ? (k->rx / st + 1) * st : (k->rx + st - 1) / st * st - st;
		if (k->rx < 1800000) k->rx = 130000000 / st * st;
		else if (k->rx > 130000000) k->rx = (1800000 + st - 1) / st * st;
		else if (!tunes(k->rx)) k->rx = d > 0 ? (84000000 + st - 1) / st * st : 66000000 / st * st;
		k->tx = set.v[S_ARS] ? autoTx(k->rx) : k->rx + off;
		cur[s] = *k;
		return true;
	}
	Chan c;
	for (int i = 0, n = set.ch[s], m = NCH; i < m; i++) {
		n = (n + d + m) % m;
		if (chRead(n, &c, name[s]) && inZone(&c, s) && (!scanning || c.scan)) { set.ch[s] = n; cur[s] = c; return true; }
		feed();
	}
	loadSide(s);
	return false;
}
static void stepKey(int d)
{
	if (scanning) {	/* go on, that way */
		scanDir = d;
		parked = false;
		vibF = 0;
		if (!scanNext(d)) { scanning = false; say("None to scan"); return; }
		rfRx(set.side);
		scanAt = ms;
		lostAt = ms - 3000;	/* don't wait for the signal just left */
		redraw = true;
		return;
	}
	reverse = false;
	if (!scanNext(d)) say("Zone is empty");
	touchSet();
	applySide();
}
static int zoneFirst(int s)	/* the first channel of its zone, -1: it is empty */
{
	Chan k;
	for (int n = 0; n < NCH; n++) { feed(); if (chRead(n, &k, 0) && inZone(&k, s)) return n; }
	return -1;
}
static SMALL bool zoneOut(int s) { Chan k; return !(chRead(set.ch[s], &k, 0) && inZone(&k, s)); }	/* its channel isn't in its zone */
/* Switched on: the computer may have chosen other zones, or changed what is in them. An empty one isn't kept */
static void zoneStart(void)
{
	for (int s = 0; s < 2; s++) {
		if (!ZN(s)) continue;
		int n = zoneFirst(s);
		if (n < 0) { ZN(s) = 0; touchSet(); }
		else if (set.mr[s] && zoneOut(s)) { set.ch[s] = n; touchSet(); }
	}
}
static SMALL void zoneSet(int z)	/* for the side in use. The other one stays as it is */
{
	int s = set.side, n;
	ZN(s) = z;
	scanning = reverse = false;
	set.mr[s] = 1;
	if (zoneOut(s) && (n = zoneFirst(s)) >= 0) set.ch[s] = n;
	loadSide(s);
	touchSet();
	applySide();
}
static void vfoKey(void)	/* channels or VFO */
{
	int s = set.side;
	set.mr[s] ^= 1;
	if (set.mr[s] && !chRead(set.ch[s], &cur[s], 0) && !scanNext(1)) say("No channels");	/* its channel was deleted: the next one */
	loadSide(s); touchSet(); applySide();
}
static SMALL void actKey(int a)
{
	int s = set.side;
	switch (a) {
	case 1: monitor = !monitor; if (monitor && !audio && act != s) applySide(); break;	/* not the other side, where dual watch may be just now */
	case 2:
		if (scanning) { scanHere(); break; }
		scanning = true; parked = false; scanDir = 1; heardCh = set.ch[s]; heardF = cur[s].rx; scanAt = ms; monitor = reverse = false;	/* nothing heard: back to here */
		break;
	case 3: specOpen(); return;
	case 5: mPut(M_PWR, (cur[s].pwr + 1) % 3); return;
	case 6: set.side ^= 1; scanning = reverse = false; touchSet(); applySide(); break;
	case 7: set.v[S_THEME] = (set.v[S_THEME] + 1) % 12; theme(); touchSet(); say(themeNames[set.v[S_THEME]]); break;
	case 8: set.v[S_THEME] = set.v[S_THEME] == 10 ? 0 : 10; theme(); touchSet(); break;
	case 9: openPage(P_LIST); break;
	case 10: openPage(P_COPY); break;
	case 11: openPage(P_HEARD); break;
	case 12: openPage(P_WX); break;
	case 13:
		if (cur[s].rx == cur[s].tx) { say("No shift here"); break; }
		reverse = !reverse; scanning = false; applySide(); break;
	case 14: openPage(P_DTMF); break;
	case 15: locked = true; say("Keys locked"); break;
	case 16: scanStop(); monitor = reverse = false; vfoKey(); return;
	case 17: openPage(P_QUICK); return;
	case 18: { static char t[] = "Squelch 0"; set.v[S_SQL] = (set.v[S_SQL] + 1) % 10; t[8] = '0' + set.v[S_SQL]; touchSet(); applySide(); say(t); break; }
	case 19: openPage(P_ZONE); break;
	case 20: openPage(P_FM); break;
	case 21: openPage(P_REC); break;
	case 22: { static u8 l = 3; if (SV(S_VOX)) { l = SV(S_VOX); SV(S_VOX) = 0; } else SV(S_VOX) = l; touchSet(); applySide(); say(SV(S_VOX) ? "VOX on" : "VOX off"); break; }
	case 23: SV(S_REC) ^= 1; touchSet(); if (!SV(S_REC)) recStop(); say(SV(S_REC) ? "Recording calls" : "Recording off"); break;
	}
	redraw = true;
}
static void digit(int d)
{
	int s = set.side, need = set.mr[s] ? 3 : 6;
	typed[typedN++] = '0' + d;
	typedAt = ms;
	scanning = reverse = false;
	redraw = true;
	if (typedN < need) return;
	u32 v = 0;
	for (int i = 0; i < typedN; i++) v = v * 10 + typed[i] - '0';
	typedN = 0;
	if (set.mr[s]) {
		Chan c;
		char n[13];
		if (v < 1 || v > NCH || !chRead(v - 1, &c, n)) { say("Empty channel"); return; }
		set.ch[s] = v - 1;
		loadSide(s);
	} else {
		v *= 100;	/* kHz to 10 Hz */
		if (v % 1000 == 200 || v % 1000 == 700) v += 50;	/* 12.5 and 6.25 kHz channels end in 2.5 */
		if (!tunes(v)) { say("18-660, 840-1300"); return; }
		Chan *k = &set.vfo[s];
		k->rx = v;
		k->tx = autoTx(v);
		cur[s] = *k;
	}
	touchSet();
	applySide();
}
static void onKey(int k, bool longPress)
{
	if (k == KSTAR && longPress) { locked = !locked; say(locked ? "Keys locked" : "Unlocked"); return; }
	if (locked && k < KS1) { say("Hold * to unlock"); return; }
	if (specOn) { if (!longPress) specKey(k); return; }
	if (menuOn) { if (!longPress) menuKey(k); else if (k == KEXIT) { if (editing) menuKey(k); menuOn = false; redraw = true; } return; }	/* held EXIT closes it from anywhere */
	if (page) { if (!longPress) pageKey(k); else if (k <= K9 && page == (set.k[k] == 20 ? P_FM : set.k[k] == 12 ? P_WX : P_NONE)) leavePage(true); return; }	/* the key that opened it */
	if (longPress) {
		if (k <= K9) actKey(set.k[k]);
		else if (k == KMENU) openPage(P_QUICK);
		else if (k == KEXIT) actKey(set.k[H_EXIT]);
		else if (k == KHASH) actKey(set.k[H_HASH]);
		else if (k == KAB) actKey(set.k[H_R]);
		else if (k == KX) actKey(set.k[H_L]);
		else if (k == KS1 || k == KS2) actKey(set.k[k == KS1 ? H_S1 : H_S2]);
		return;
	}
	if (k <= K9) { digit(k); return; }
	typedN = 0;
	switch (k) {
	case KUP: stepKey(1); break;
	case KDOWN: stepKey(-1); break;
	case KMENU: scanHere(); menuOn = true; mIn = editing = reverse = false; redraw = true; break;
	case KAB: actKey(set.k[H_PR]); break;
	case KX: actKey(set.k[H_PL]); break;
	case KHASH: actKey(set.k[H_PHASH]); break;
	case KSTAR: actKey(set.k[H_PSTAR]); break;
	case KS1: actKey(set.v[S_SK1]); break;
	case KS2: actKey(set.v[S_SK2]); break;
	case KEXIT:
		if (scanning) { scanHere(); break; }
		if (monitor || reverse) { bool v = reverse; monitor = reverse = false; if (v) applySide(); redraw = true; break; }
		actKey(6);	/* side A or B */
	}
}
static bool pttWait;	/* released first, before it can transmit again */
static void keys(void)
{
	static u8 rd, down = KNONE;
	static u32 heldAt;
	static bool done = true;
	while (rd != keyW) {
		u8 k = keyQ[rd++ & 15];
		if (set.v[S_UD] && (k == KUP || k == KDOWN)) k = KUP + KDOWN - k;
		bool pttB = k >= KS1 && k <= KS2 && set.v[k == KS1 ? S_SK1 : S_SK2] == 4;
		if (txOn) txEnd();
		if (down < KPTT && !done) { light(); beep(1000, 25); onKey(down, false); }
		down = k; done = false; heldAt = ms;
		if (k == KNONE) { pttWait = false; done = true; }
		if ((k == KPTT || pttB) && !pttWait) {
			done = pttWait = true;
			if (keyNow != k) continue;	/* let go of already */
			light();
			typedN = 0;
			bool code = page == P_DTMF;
			scanStop();
			if (editing && (mi == M_THEME || mi == M_BRIGHT)) touchSet();	/* it stays as it is shown */
			scanning = monitor = reverse = menuOn = editing = false;
			leavePage(false);
			if (specOn) { specOn = false; fmStop(); loadSide(set.side); }
			if (txBegin(pttB ? 1 : set.side)) { if (code && set.dtmf[0]) dtmfSend(); }
			else rfRx(set.side);
			redraw = true;
		} else if (k == KPTT) done = true;
	}
	if (txOn && !voxTx && keyNow == KNONE) txEnd();
	if (done || ms - heldAt <= 700) return;
	if ((down == KUP || down == KDOWN) && specOn) { done = true; light(); if (!locked) { beep(1500, 40); restart = true; } return; }	/* a new scan */
	if ((down == KUP || down == KDOWN) && page == P_FM && !menuOn) { done = true; light(); if (!locked) { fmSeek(down == KUP ? 1 : -1); touchSet(); } return; }
	if (down == KUP || down == KDOWN) { heldAt = ms - 600; light(); if (!locked) { if (menuOn) menuKey(down); else if (page) pageKey(down); else stepKey(down == KUP ? 1 : -1); } return; }
	done = true;
	light();
	beep(1500, 40);
	onKey(down, true);
}
static void knob(void)	/* channel knob: one step for each click */
{
	static u8 up, dn;
	int d = up != knobUp ? 1 : dn != knobDn ? -1 : 0;
	if (d > 0) up++; else if (d) dn++;
	if (!d || locked || txOn) return;
	if (set.v[S_KNOB]) d = -d;
	light();
	if (menuOn) menuKey(d > 0 ? KUP : KDOWN); else if (specOn) specKey(d > 0 ? KUP : KDOWN); else if (page) pageKey(d > 0 ? KUP : KDOWN); else stepKey(d);
}

/* ================= cable ================= */
/* The factory's loader writes the program memory. It stays on when the first flash sector starts with A4 49. */
static void __attribute__((noreturn)) loader(void)
{
	static const u8 f[2] = { 0xA4, 0x49 };
	txEnd();
	mute();
	if (setDirty) setSave();
	sfErase(0);
	sfWrite(0, f, 2);
	for (;;) reboot();
}
/* Reading and writing, in the words of the factory's loader, so that every program for this radio works with both. The lamp flashes:
 * green reading, red writing. Program memory can be read here too. To write it the factory's loader takes over, but only in the update
 * mode, with PTT held while switching on. Otherwise the answer is a refusal, which KITSUNE CPS explains, and the screen says what to do */
static u32 be32(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static u8 *const lb = (u8 *)bandPx, *const lInv = (u8 *)bandPx + 1100;	/* a packet; the table turned round */
static u8 lr;
static u32 lsum;
static void lput(u8 b) { lsum += b; uartTx(kRandom[lr++] + b); feed(); }
static void lhead(const char *six) { lr = ms; uartTx(lr); for (int i = 0; i < 6; i++) lput(six[i]); lsum = 0x5AA5; }
static void lend(void) { u32 s = lsum; for (int i = 24; i >= 0; i -= 8) lput(s >> i); }
static bool lok(u32 from, u32 to) { u32 s = 0x5AA5; for (u32 i = from; i < to; i++) s += lb[i]; return s == be32(lb + to); }
static void lread(u32 a, u32 n)
{
	u8 c[64], k = ms;
	lhead("\x5a\x64\x99\xa8\xb6\x7a");
	for (int i = 7; i < 13; i++) lput(lb[i]);
	for (u32 i = 0; i < n; i++) {
		if (!(i & 63)) {
			if (a < 0x20000) memcpy(c, (const u8 *)0x08000000 + a, 64);
			else if (a >= 0x40000) sfRead(a - 0x40000, c, 64);
			else memset(c, 255, 64);
			a += 64;
		}
		lput(lInv[c[i & 63]] + kRandom[i & 255] - kCode[k]);
	}
	lput(k);
	lend();
}
static bool lwrite(u32 a, const u8 *d, u32 n)	/* a sector is erased with its first block; elsewhere in it the rest is kept */
{
	u32 o = a & 4095, s = a - o;
	if (o + n > 4096 || a >= 0x400000 || a < 0x4000) return false;	/* the calibration is below */
	sfRead(s, big.sec, 4096);
	bool clean = true;
	for (u32 i = 0; i < n; i++) if (big.sec[o + i] != 255) clean = false;
	if (!o || !clean) {
		sfErase(s);
		if (o) { memcpy(big.sec + o, d, n); sfWrite(s, big.sec, 4096); }
	}
	if (!o || clean) sfWrite(a, d, n);
	sfRead(a, big.sec, n);
	return !memcmp(big.sec, d, n);
}
static void lflash(int lamp)
{
	static u32 at;
	if (ms - at < 120) return;
	at = ms;
	R32(PA + 0x18) = 1u << (27 - lamp);	/* the other one off */
	R32(PA + 0x14) ^= 1u << lamp;
}
#define NOPTT "\x5a\x50\x54\x54\x3f\x3f"	/* not one of the loader's answers */
static void link(bool update)
{
	if (txOn) txEnd();
	fmStop();
	mute();
	recStop();
	audioStop();
	still();
	if (setDirty) setSave();
	setBg(0, 128, T_UP);
	box(0, 0, 160, 128);
	const char *t = update ? "FIRMWARE UPDATE" : "PC LINK";
	text(&FM, 80 - width(&FM, t) / 2, 44, t, th[T_ACC], th[T_ACC]);
	t = update ? "Don't switch off" : "Reading and writing";
	text(&FS, 80 - width(&FS, t) / 2, 72, t, th[T_INK], th[T_INK]);
	light();
	for (int i = 0; i < 256; i++) lInv[kCode[i]] = i;
	HI(LED_RX); HI(LED_TX);
	if (update) LO(LED_RX);
	u32 last = ms;
	bool said = !update, told = false;
	rxn = 0; rxp = lb; rxMax = 1100;
	if (said) { lhead("\x5a\x33\x75\x69\xca\xbb"); }
	for (;;) {
		feed();
		if (rxn && ms - rxt > 150) rxn = 0;	/* a packet that never ends */
		if (!said && keyNow == KEXIT) { while (keyNow != KNONE) feed(); wait(50); reboot(); }
		if (ms - last > (said ? 20000 : 180000)) reboot();
		if (rxn < 7) continue;
		u8 op = lb[2] - kRandom[(u8)(lb[0] + 1)];
		u32 want = op == 0x46 ? 17 : op == 0x45 ? 13 : 7;
		if (rxn < want) continue;
		if (op == 0x45) {
			u8 r = lb[0] + 10;
			u32 n = (u8)(lb[11] - kRandom[r]) << 8;
			n |= (u8)(lb[12] - kRandom[(u8)(r + 1)]);
			if (n > 1024) { rxn = 0; continue; }
			want += n + 5;
			if (rxn < want) continue;
		}
		u8 r = lb[0];
		for (u32 i = 1; i < want; i++) lb[i] -= kRandom[r++];
		rxn = 0;
		u32 a = be32(lb + 7), n = lb[11] << 8 | lb[12];
		if (!memcmp(lb + 1, "\x5a\x33\x57\x96\xac\xbb", 6)) lhead("\x5a\x33\x75\x69\xca\xbb");
		else if (!memcmp(lb + 1, "\x5a\x13\x22\x43\x25\x57", 6)) { wait(20); reboot(); }
		else if (!memcmp(lb + 1, "\x5a\x46\x99\x8a\x6b\xa7", 6) && n <= 1024 && lok(7, 13)) {
			lflash(14);
			lread(a, n);
		} else if (!memcmp(lb + 1, "\x5a\x45\x88\x79\x52\x96", 6) && lok(7, 14 + n)) {
			u8 k = kCode[lb[13 + n]];
			if (a < 0x40000) {
				if (update) loader();	/* the program asks again, and the loader answers */
				lhead(NOPTT);
				lend();
				if (!told) {
					told = true;
					box(0, 40, 160, 48);
					text(&FM, 80 - width(&FM, "TO UPDATE") / 2, 44, "TO UPDATE", th[T_ACC], th[T_ACC]);
					t = "Hold PTT and switch on";
					text(&FS, 80 - width(&FS, t) / 2, 72, t, th[T_INK], th[T_INK]);
				}
				last = ms;
				continue;
			}
			for (u32 i = 0; i < n; i++) lb[13 + i] = kCode[(u8)(lb[13 + i] - kRandom[i & 255] + k)];
			lflash(13);
			if (!lwrite(a - 0x40000, lb + 13, n)) continue;
			lhead("\x5a\x54\x88\x97\x25\x69");
			lend();	/* ten bytes: programs wait for all of them */
		} else continue;
		said = true;
		last = ms;
	}
}
static void cable(void)	/* a computer says hello: a seed, then six bytes hidden with the table */
{
	static const u8 hello[6] = { 0x5A, 0x33, 0x57, 0x96, 0xAC, 0xBB };
	if (!rxn || ms - rxt < 4) return;
	u8 r = rxb[0], i = 0;
	if (rxn >= 7) while (i < 6 && (u8)(rxb[i + 1] - kRandom[r++]) == hello[i]) i++;
	rxn = 0;
	if (i == 6) link(false);
}

/* ================= the program ================= */
static u32 vibAt, openAt;
static void radioTask(void)
{
	static u32 at, wxAt, tick;
	if (ms - at < 10) return;
	at = ms;
	if ((s32)(ms - motorEnd) >= 0) still();
	if (txOn) {
		static const u16 lim[] = { 0, 30, 60, 120, 180, 240, 300 };
		micLevel = rfRead(0x64);
		if (ms - tick >= 1000) { tick = ms; drawStatus(); }
		if (ms - txStart > (set.v[S_TOT] ? lim[set.v[S_TOT]] * 1000u : voxTx ? 180000u : 0xFFFFFFFFu)) { txEnd(); say("Time limit"); beep(600, 200); }
		return;
	}
	if (page == P_COPY && cp.state < 2) { cpTask(); return; }
	if (wxPeek) {	/* a quick look at the weather channel: is the alert tone on? */
		if (page || monitor || scanning || ms - keyAt < 2000) { rfRx(act); return; }
		if (wxHear()) {
			openPage(P_WX);
			wxOnly = true;
			goto alert;
		}
		if (ms - wxAt > (wxTone ? 900 : (rfRead(0x0C) & 2) ? 500 : 120)) rfRx(act);
		return;
	}
	if (page == P_WX && wxHear() && !wxAlert) {
alert:
		wxTune(set.wx);
		wxAlert = true;
		light();
		for (int i = 0; i < 6; i++) { HI(AMP); toneOut(i & 1 ? 1100 : 800); wait(180); toneOut(0); }
		if (!audio) LO(AMP);
		redraw = true;
	}
	if (asleep) {
		if (monitor || scanning || page || specOn || SV(S_VOX) || ms - keyAt < 3000) rfRx(act);
		else if (ms - dualAt > 310) rfRx(set.v[S_DUAL] ? act ^ 1 : set.side);
		return;
	}
	fmTask();
	bool o = rfOpen();
	if (o) { rssi = rfRead(0x67) & 0x1FF; lostAt = ms; }
	if (o && !audio && !(page == P_WX && wxOnly && !wxAlert)) {
		fmStop();
		audioOn();
		light();
		if (SV(S_REC)) recStart();
		/* A signal that breaks up doesn't start it again, but another channel does, and every time the scan stops */
		if (!monitor && !TUNED(page) && set.v[S_SQL] && (vibF != cur[act].rx || ms - vibAt > 5000)) buzz();
		vibF = cur[act].rx;
		openAt = ms;
		if (scanning && set.v[S_RESUME] == 2) parked = true;	/* UP, DOWN or the knob go on */
		if (scanning) { heardCh = set.ch[set.side]; heardF = cur[set.side].rx; }
		if (page != P_WX && page != P_COPY && !monitor && set.v[S_SQL]) hear();
		redraw = true;
	} else if (!o && audio) {
		mute();
		rxOpen = false;
		redraw = true;
	}
	if (o) {
		scanAt = dualAt = vibAt = ms;
		if (!scanning || set.v[S_RESUME] != 1 || ms - openAt < 5000 || keyNow != KNONE || !scanNext(scanDir)) return;
		rfRx(set.side);	/* heard enough of this one */
		vibF = 0;
		redraw = true;
		return;
	}
	if (page == P_FM && !fmPlay && ms - lostAt > 500) {
		if (!fmStart()) { leavePage(true); say("No FM chip found"); }
		return;
	}
	if (TUNED(page)) return;
	bool quiet = ms - lostAt > 2000;	/* stay a moment after a signal */
	if (scanning) {
		if (!parked && keyNow == KNONE && (quiet || !rssi) && ms - scanAt > 60 && !(busyAt && ms - busyAt < 250)) {
			vibF = 0;
			if (!scanNext(scanDir)) { scanning = false; say("None to scan"); return; }
			rfRx(set.side);
			scanAt = ms;
			if (!page) drawSide(set.side);	/* every channel is shown; the receiver settles meanwhile */
		}
		return;
	}
	if (!quiet || menuOn || ms - dualAt <= 110 || (busyAt && ms - busyAt < 250)) return;
	if (set.v[S_WX] && !page && !reverse && ms - wxAt > 6000 && ms - keyAt > 3000) {
		Chan k = cur[act];
		int s = act;
		wxAt = ms;
		cur[s] = (Chan){ 16200000 + wxF[set.wx], 16200000 + wxF[set.wx], 0xFFFF, 0xFFFF, 1, 1, 0, 0, 1 };
		rfRx(s);
		cur[s] = k;
		rfWrite(0x51, 0x9440);
		rfWrite(0x07, 5420);
		wxTone = 0;
		wxPeek = true;
		return;
	}
	if (SV(S_VOX)) { if (act != set.side) rfRx(set.side); return; }	/* the chip listens to the microphone all the time: no second side, no pauses */
	if (!set.v[S_DUAL] && act != set.side) { rfRx(set.side); return; }	/* dual watch was switched off, or PTT was for side B */
	if (set.v[S_SAVER] && !page && !reverse && ms - lostAt > 6000 && ms - keyAt > 6000) {	/* the receiver rests two thirds of the time */
		rfWrite(0x30, 0);
		asleep = true;
		return;
	}
	if (set.v[S_DUAL] && !reverse && (!page || page == P_FM)) rfRx(act ^ 1);
}

/* VOX: speaking switches the transmitter on, as in the factory's firmware: three times in a row the chip hears a voice.
 * Not while something is received or played, and not right after a key: that would be the loudspeaker or the case. */
static void voxTask(void)
{
	static const u16 hang[] = { 1000, 500, 1500, 2000, 3000 };
	static u32 at, heardAt, quietAt;
	static u8 n;
	if (!SV(S_VOX) || ms - at < 10) return;
	at = ms;
	if (txOn) {
		if (!voxTx) return;
		if (rfRead(0x0C) & 4) heardAt = ms;
		else if (ms - heardAt > hang[SV(S_HANG)]) txEnd();
		return;
	}
	if (specOn || menuOn || page || playing || fmPlay || motor || scanning || monitor || audio || asleep || wxPeek || act != set.side
		|| keyNow != KNONE || ms - keyAt < 500 || ms - lostAt < 700 || ms - dualAt < 300) { n = 0; quietAt = ms; return; }
	if (!(rfRead(0x0C) & 4)) { n = 0; if (ms - quietAt > 200) voxArm = true; return; }
	quietAt = ms;
	if (!voxArm || ++n < 3) return;
	n = 0;
	voxArm = false;
	if (txStop(set.side)) return;	/* a channel that only receives: no complaint at every word */
	light();
	if (txBegin(set.side)) { voxTx = true; heardAt = ms; }
}

/* Soon after the last change: the radio's switch cuts the power without a warning */
static void saveTask(void) { if (setDirty && (s32)(ms - setDirty) > 600 && !txOn && !editing) setSave(); }

int main(void)
{
	hwInit();
	mixInit();
	wait(20);
	volts = battery();
	setLoad();
	chInit();
	fmLoad();
	unify();
	recInit();
	theme();
	lcdInit();
	rfInit();
	rfMic();
	if (!IN(PA, 6)) {	/* PTT held while switching on: the update mode of all MIKA and KITSUNE radios */
		wait(100);
		if (!IN(PA, 6)) link(true);
	}
	bootScreen();
	lightSet();
	if (set.fresh) {
		u8 side = set.side;
		set.fresh = 0;
		for (int s = 0; s < 2; s++) { set.side = s; set.mr[s] = 1; set.ch[s] = s ? 249 : NCH - 1; if (!scanNext(1)) set.ch[s] = 0; }
		set.side = side;
	}
	zoneStart();
	loadSide(0);
	loadSide(1);
	if (!(SV(S_SDARK) & 2)) { tone(880, 60); tone(1175, 60); }
	wait(1100);
	rfRx(set.side);
	redraw = true;
	light();
	pttWait = keyNow != KNONE;	/* held since switching on: not a wish to transmit */
	u32 bat = 0, met = 0;
	for (;;) {
		feed();
		cable();
		if (specOn) { keys(); if (specOn) { specTask(); if (specOn && ms - keyAt > 600000) specKey(KEXIT); } continue; }
		keys();
		for (int i = 0; i < 8; i++) knob();
		voxTask();
		if (playing) playTask(); else radioTask();
		recTask();
		scanLamp();
		saveTask();
		if (note && ms - noteAt > 1300) { note = 0; redraw = true; }
		if (typedN && ms - typedAt > 5000) { typedN = 0; redraw = true; }
		if (ms - bat > 1000) {
			bat = ms;
			u32 o = volts / 10;
			if (!txOn && !aMode) volts = battery();	/* the sound uses the same converter */
			if (o != volts / 10 && !menuOn && !page && lit) drawStatus();
			if (page == P_HEARD && lit && !redraw) listDraw(false);
		}
		static const u8 lt[] = { 0, 5, 10, 20, 30, 60, 1 };
		if (lit && set.v[S_LIGHT] && !txOn && !audio && ms - keyAt > lt[set.v[S_LIGHT]] * 1000u) lightOut();
		static const u8 mo[] = { 0, 10, 20, 30, 60 };
		if ((menuOn || (page && !TUNED(page) && page != P_FM && !playing)) && set.v[S_MENU] && ms - keyAt > mo[set.v[S_MENU]] * 1000u) {	/* nobody there: a change that wasn't confirmed is dropped */
			if (menuOn) { if (editing) menuKey(KEXIT); menuOn = false; } else leavePage(true);
			redraw = true;
		}
		if (redraw && !specOn) { if (menuOn) drawMenu(); else if (page) drawPage(); else drawMain(); }
		if (ms - met > 80 && !menuOn && !page && lit) { met = ms; if (!note) drawMeter(act); }
	}
}
