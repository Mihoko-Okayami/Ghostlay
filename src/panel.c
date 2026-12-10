#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "battery.h"
#include "cfg.h"
#include "gfx.h"
#include "lang.h"
#include "laser.h"
#include "main.h"
#include "notif.h"
#include "panel.h"
#include "udp.h"
#include "vr.h"
#include "winnotif.h"

#define PW 1280
#define PH 800
#define PANEL_M 0.9f
#define MPX (PANEL_M / PW)
#define GW 705
#define GH 56
#define BAR_X 464.0f
#define GX_OFF ((GW / 2.0f - (BAR_X + 120)) * MPX)
#define GY_OFF (-(PH / 2.0f + 16 + GH / 2.0f) * MPX)
#define WHEEL 320
#define MAXHIT 128
#define PRESETS 6
#define DEV_TYPES 3
#define OK_I 0x6FD39Au
#define OK_T 0x8FE0B0u
#define CX 408.0f
#define CR 1216.0f
#define TOP 112.0f
#define GAP 24.0f
#define RH 88.0f
#define R1 64.0f
#define CLIP_Y 104.0f
#define SW_X 1128.0f
#define SL_X 792.0f
#define SL_W 312.0f
#define SEG_X 896.0f
#define SEG_W 160.0f
#define HDR_CLOSE 1168.0f
#define HDR_BTN 264.0f
#define HDR_MAX 348.0f
#define LANG_COLS 3
#define LANG_W 304.0f
#define SCROLL_V 1200.0f
#define SCROLL_MIN 120.0f

enum { PG_GENERAL, PG_WATCH, PG_CARDS, PG_NOTIF, PG_ALERTS, PG_COLOR, PG_NAV = PG_COLOR };

enum { KP_NONE, KP_HTML, KP_PORT, KP_TIER };

enum { KEY_BS = 16, KEY_CLR };

enum { KS_OK, KS_EMPTY, KS_BAD, KS_TAKEN };

enum { F_T22B, F_T22, F_T20, F_T20B, F_T18, F_D28, F_D32, F_D22, F_D24, F_D52, F_D20, F_D30, F_D40, F_COUNT };

enum { K_FILL, K_ACCENT, K_GHOST, K_DANGER };

enum {
	W_NONE, W_NAV, W_CLOSE = W_NAV + PG_NAV, W_BACK, W_SCRIM, W_LANG, W_LANG_OPT, W_AUTOLAUNCH = W_LANG_OPT + LANG_COUNT, W_QUIT,
	W_WRIST, W_WRIST_R, W_SIZE, W_ANGLE, W_OPACITY, W_CLOCK, W_CLOCK24, W_CHOOSE, W_MEDIA, W_WHEEL, W_BRIGHT, W_HTML, W_COLOR_RESET, W_PRESET, W_TEST_NOTIF = W_PRESET + PRESETS,
	W_POS_RESET, W_WATCH_RESET, W_DISPLAY_RESET, W_DUR_RESET, W_NBEH_RESET, W_ABEH_RESET, W_TIER_RESET, W_DIST, W_HEIGHT, W_HOFF, W_NSIZE, W_MIN_DEC, W_MIN_INC, W_MAX_DEC, W_MAX_INC, W_NSOUND, W_VOLUME, W_UDP, W_PORT, W_PORT_DEFAULT, W_DISCORD, W_NOTIFS,
	W_PREVIEW, W_TEST_ALERT, W_ALERTS, W_ASOUND, W_AVOLUME, W_CHARGE, W_ADND, W_TIER_ADD, W_TIER, W_TIER_DEL = W_TIER + MAX_TIERS, W_DEV = W_TIER_DEL + MAX_TIERS,
	W_KEY = W_DEV + DEV_TYPES, W_KEY_BS = W_KEY + KEY_BS, W_KEY_CLR, W_KP_DEF, W_KP_OK, W_KP_CLOSE
};

struct hit {
	int id;
	float x, y, w, h;
};

struct btn {
	float h, r, pl, pr, gap, isz;
	int font, kind;
	bool center;
};

static const struct btn b_head = { 64, 16, 20, 20, 10, 26, F_T22B, K_FILL, true };
static const struct btn b_hacc = { 64, 16, 20, 20, 10, 26, F_T22B, K_ACCENT, true };
static const struct btn b_back = { 64, 16, 12, 20, 8, 28, F_T22B, K_FILL, false };
static const struct btn b_ghost = { 56, 12, 12, 8, 10, 22, F_T20B, K_GHOST, false };
static const struct btn b_small = { 56, 12, 16, 20, 10, 22, F_T22B, K_FILL, false };
static const struct btn b_quit = { 56, 12, 20, 24, 12, 24, F_T22B, K_DANGER, true };
static const uint32_t presets[PRESETS] = { 0xF5B544, 0x7CC8FF, 0xB9A6FF, 0xECE6DA, 0x8EE3C8, 0xFF9FCB };
static const WCHAR hexd[] = L"0123456789ABCDEF";
static struct ovl ovl, grab;
static struct laser_target lt_panel, lt_grab;
static struct gx_tex *tex, *gtex;
static struct gx_bmp *wheel;
static bool is_open, dd, dirty, gdirty, ghover, drag, wheel_done, wheel_ok, fresh, inner, stick, previewing;
static int page, hover, active, kp, nhit, wn, minute = -1, glang = -1, fnt[F_COUNT];
static WCHAR kv[8];
static float mx, my, ch, cs, cv, sec_x, sec_w, sec_top, fade = 1, scroll, smax, bottom;
static uint32_t seen_gen, gfx_gen, gacc;
static HmdMatrix34_t xf;
static const HmdMatrix34_t grab_local = { { { 1, 0, 0, GX_OFF }, { 0, 1, 0, GY_OFF }, { 0, 0, 1, 0 } } };
static struct udp_status udp;
static struct hit hits[MAXHIT];

#ifdef GL_TESTS
static const SYSTEMTIME sample_time = { 2026, 10, 5, 23, 21, 47, 7, 0 };
static bool sample;
#endif

static void fonts(void) {
	static const struct { enum gx_family f; float s; int w; } d[F_COUNT] = { [F_T22B] = { GF_TEXT, 22, 600 }, [F_T22] = { GF_TEXT, 22, 500 }, [F_T20] = { GF_TEXT, 20, 500 }, [F_T20B] = { GF_TEXT, 20, 600 }, [F_T18] = { GF_TEXT, 18, 500 }, [F_D28] = { GF_DISPLAY, 28, 600 }, [F_D32] = { GF_DISPLAY, 32, 600 }, [F_D22] = { GF_DISPLAY, 22, 600 }, [F_D24] = { GF_DISPLAY, 24, 600 }, [F_D52] = { GF_DISPLAY, 52, 600 }, [F_D20] = { GF_DISPLAY, 20, 600 }, [F_D30] = { GF_DISPLAY, 30, 600 }, [F_D40] = { GF_DISPLAY, 40, 600 } };
	int i;
	for (i = 0; i < F_COUNT; i++) {
		fnt[i] = gx_font(d[i].f, d[i].s, d[i].w);
	}
}

static struct gx_color wa(float a) {
	return (struct gx_color){ 1, 1, 1, a };
}

static struct gx_color tint(struct gx_color c, int k) {
	return k ? col_mix(c, col_rgb(k == 2 ? 0 : 0xFFFFFF), 0.12f) : c;
}

static float tw(int f, const WCHAR *s, int fl) {
	return gx_measure(fnt[f], s, 0, fl, NULL);
}

static float text(int f, const WCHAR *s, float x, float y, float w, float h, struct gx_color c, int fl) {
	return gx_text(fnt[f], s, x, y, w, h, c, fl);
}

static float lh(int f) {
	return f == F_T22B || f == F_T22 ? 26 : 24;
}

static void wtext(int f, const WCHAR *s, float x, float y, float w, float h, struct gx_color c, int fl) {
	int n = 1;
	gx_measure(fnt[f], s, w, GT_WRAP | GT_LINES(2) | GT_ELLIPSIS | fl, &n);
	n = n < 1 ? 1 : n;
	text(f, s, x, y + (h - n * lh(f)) / 2, w, lh(f), c, GT_WRAP | GT_LINES(2) | GT_ELLIPSIS | fl);
}

static float fitw(int f, const WCHAR *s, float fw) {
	float n = tw(f, s, 0);
	return n <= fw ? n : fminf(fw, gx_measure(fnt[f], s, fw, GT_WRAP | GT_LINES(2), NULL));
}

static void hit(int id, float x, float y, float w, float h) {
	float t;
	if (nhit >= MAXHIT || fade != 1) return;
	if (inner) {
		y -= scroll;
		t = fmaxf(y, CLIP_Y);
		h = fminf(y + h, PH) - t;
		y = t;
		if (h <= 0) return;
	}
	hits[nhit++] = (struct hit){ id, x, y, w, h };
}

static const struct hit *hit_find(int id) {
	int i;
	for (i = 0; i < nhit; i++) {
		if (hits[i].id == id) return &hits[i];
	}
	return NULL;
}

static int hit_at(float x, float y) {
	const struct hit *h;
	int i;
	for (i = nhit - 1; i >= 0; i--) {
		h = &hits[i];
		if (x >= h->x && y >= h->y && x < h->x + h->w && y < h->y + h->h) return h->id;
	}
	return W_NONE;
}

static int range_of(int id) {
	static const struct { int id, r; } sliders[] = { { W_SIZE, CR_WATCH_SIZE }, { W_ANGLE, CR_WATCH_ANGLE }, { W_OPACITY, CR_WATCH_OPACITY }, { W_DIST, CR_NOTIF_DIST }, { W_HEIGHT, CR_NOTIF_ANGLE }, { W_HOFF, CR_NOTIF_HOFF }, { W_NSIZE, CR_NOTIF_SIZE }, { W_VOLUME, CR_NOTIF_VOLUME }, { W_AVOLUME, CR_ALERT_VOLUME } };
	int i;
	for (i = 0; i < (int)ARRAYSIZE(sliders); i++) {
		if (sliders[i].id == id) return sliders[i].r;
	}
	return -1;
}

static bool is_slider(int id) {
	return id == W_BRIGHT || id == W_WHEEL || range_of(id) >= 0;
}

static int st(int id) {
	return !id ? 0 : active == id ? 2 * (hover == id || is_slider(id)) : !active && hover == id;
}

static void now_time(SYSTEMTIME *t) {
	GetLocalTime(t);
#ifdef GL_TESTS
	if (sample) {
		*t = sample_time;
	}
#endif
	minute = t->wMinute;
}

static void read_status(void) {
#ifdef GL_TESTS
	if (sample) return;
#endif
	udp_status(&udp);
	wn = winnotif_status();
}

static void dim(bool on) {
	if (on == (fade < 1)) return;
	fade = on ? 0.4f : 1;
	if (on) {
		gx_layer_push(fade);
	} else {
		gx_layer_pop();
	}
}

static void changed(void) {
	cfg_changed();
	dirty = true;
}

static void set_i(int *p, int v) {
	if (*p == v) return;
	*p = v;
	changed();
}

static void set_b(bool *p, bool v) {
	if (*p == v) return;
	*p = v;
	changed();
}

static void set_f(float *p, float v) {
	if (*p == v) return;
	*p = v;
	changed();
}

static void set_r(int r, float v) {
	if (cfg_set(r, v)) {
		changed();
	}
}

static void flip(bool *b) {
	*b = !*b;
	changed();
}

static void set_accent(uint32_t c) {
	if (g_cfg.accent == c) return;
	g_cfg.accent = c;
	changed();
}

static void sync_hsv(void) {
	col_to_hsv(g_cfg.accent, &ch, &cs, &cv);
}

static bool bake(void) {
	const float c = WHEEL / 2.0f;
	uint8_t *p, *q;
	float dx, dy, r, a, h;
	uint32_t k;
	int x, y;
	bool ok;
	if (!wheel) {
		wheel = gx_bmp_new(WHEEL, WHEEL);
	}
	p = wheel ? malloc(WHEEL * WHEEL * 4) : NULL;
	if (!p) return false;
	for (y = 0; y < WHEEL; y++) {
		for (x = 0; x < WHEEL; x++) {
			dx = x + 0.5f - c;
			dy = y + 0.5f - c;
			r = sqrtf(dx * dx + dy * dy);
			a = fmaxf(0, fminf(1, c + 0.5f - r));
			h = atan2f(dx, -dy) * (180 / PI_F);
			k = col_hsv(h < 0 ? h + 360 : h, fminf(r / c, 1), 1);
			q = p + (y * WHEEL + x) * 4;
			q[0] = (uint8_t)((k & 255) * a + 0.5f);
			q[1] = (uint8_t)((k >> 8 & 255) * a + 0.5f);
			q[2] = (uint8_t)((k >> 16 & 255) * a + 0.5f);
			q[3] = (uint8_t)(255 * a + 0.5f);
		}
	}
	ok = gx_bmp_set(wheel, p, WHEEL * 4);
	free(p);
	return ok;
}

static void btn(int id, const struct btn *b, float x, float y, float w, enum gx_icon ic, float isw, const WCHAR *s) {
	float fw = w - b->pl - b->pr - b->isz - b->gap, t = s ? fitw(b->font, s, fw) : 0, cw = s ? b->isz + b->gap + t : b->isz, cx;
	struct gx_color fg;
	int k = st(id);
	fg = col_rgb(C_TEXT);
	if (b->kind == K_ACCENT) {
		gx_fill_rrect(x, y, w, b->h, b->r, tint(col_accent(), k));
		fg = col_on(g_cfg.accent);
	} else if (b->kind == K_DANGER) {
		gx_fill_rrect(x, y, w, b->h, b->r, col_rgba(C_CRIT, 0.12f + 0.08f * k));
		gx_stroke_rrect(x, y, w, b->h, b->r, 2, col_rgb(C_CRIT));
		fg = col_rgb(C_CRIT_T);
	} else if (b->kind == K_GHOST) {
		gx_fill_rrect(x, y, w, b->h, b->r, wa(0.07f * k));
		fg = col_rgb(C_SOFT);
	} else {
		gx_fill_rrect(x, y, w, b->h, b->r, wa(0.1f + 0.06f * k));
	}
	cx = b->center || !s ? x + (w - cw) / 2 : x + b->pl;
	gx_icon(ic, cx, y + (b->h - b->isz) / 2, b->isz, isw, fg);
	if (s) {
		wtext(b->font, s, cx + b->isz + b->gap, y, t + 1, b->h, fg, b->center ? GT_CENTER : 0);
	}
	hit(id, x, y, w, b->h);
}

static float fit(const struct btn *b, const WCHAR *s, float minw, float maxw) {
	return fminf(fmaxf(minw, ceilf(b->pl + b->isz + b->gap + tw(b->font, s, 0) + b->pr) + 1), maxw);
}

static float hdr_btn(int id, const struct btn *b, enum gx_icon ic, float isw, const WCHAR *s) {
	float w = fit(b, s, HDR_BTN, HDR_MAX), x = HDR_CLOSE - 16 - w;
	btn(id, b, x, 24, w, ic, isw, s);
	return x;
}

static void sw(int id, float x, float y, bool on) {
	int k = st(id);
	if (on) {
		gx_fill_rrect(x + 6, y + 6, 76, 44, 22, tint(col_accent(), k));
		gx_fill_circle(x + 60, y + 28, 18, col_on(g_cfg.accent));
		gx_icon(IC_CHECK, x + 50, y + 18, 20, 3, col_accent());
	} else {
		gx_fill_rrect(x + 6, y + 6, 76, 44, 22, wa(0.06f + 0.05f * k));
		gx_stroke_rrect(x + 6, y + 6, 76, 44, 22, 2, wa(0.4f));
		gx_fill_circle(x + 28, y + 28, 14, col_rgb(C_DIM));
	}
	hit(id, x, y, 88, 56);
}

static void seg(int id, float y, const WCHAR *a, const WCHAR *b, int sel) {
	struct gx_color on;
	const WCHAR *s;
	float bx, cx, t;
	int i, k;
	gx_fill_rrect(SEG_X, y, 2 * SEG_W, 56, 14, wa(0.08f));
	for (i = 0; i < 2; i++) {
		bx = SEG_X + i * SEG_W;
		s = i ? b : a;
		k = st(id + i);
		t = fminf(tw(i == sel ? F_T22B : F_T22, s, 0), SEG_W - 48);
		if (i == sel) {
			on = col_on(g_cfg.accent);
			cx = bx + (SEG_W - 28 - t) / 2;
			gx_fill_rrect(bx, y, SEG_W, 56, 14, tint(col_accent(), k));
			gx_icon(IC_CHECK, cx, y + 18, 20, 3, on);
			text(F_T22B, s, cx + 28, y, t + 1, 56, on, GT_ELLIPSIS);
		} else {
			gx_fill_rrect(bx, y, SEG_W, 56, 14, wa(0.06f * k));
			text(F_T22, s, bx + (SEG_W - t) / 2, y, t + 1, 56, col_rgb(C_SOFT), GT_ELLIPSIS);
		}
		hit(id + i, bx, y, SEG_W, 56);
	}
}

static void thumb(int id, float x, float y) {
	gx_fill_circle(x, y, 26, wa(0.08f * st(id)));
	gx_fill_circle(x, y, 18, col_rgb(C_INK));
	gx_fill_circle(x, y, 15, col_rgb(C_TEXT));
}

static void slider(int id, float x, float y, float w, bool mid) {
	float t = fmaxf(0, fminf(1, cfg_norm(range_of(id)))), p, a, b;
	p = x + t * w;
	a = mid ? fminf(p, x + w / 2) : x;
	b = mid ? fmaxf(p, x + w / 2) : p;
	gx_fill_rrect(x, y + 24, w, 8, 4, wa(0.12f));
	if (b - a >= 1) {
		gx_fill_rrect(a, y + 24, b - a, 8, 4, col_accent());
	}
	thumb(id, p, y + 28);
	hit(id, x - 28, y, w + 56, 56);
}

static void stepper(int id, float y, const WCHAR *val, int r) {
	float x = CR - 200, n = cfg_norm(r);
	bool on;
	int i;
	gx_fill_rrect(x, y, 200, 56, 14, wa(0.06f));
	for (i = 0; i < 2; i++) {
		on = i ? n < 1 : n > 0;
		gx_opacity(on ? 1 : 0.4f);
		gx_fill_rrect(x + i * 144, y, 56, 56, 14, wa(0.1f + (on ? 0.06f * st(id + i) : 0)));
		gx_icon(i ? IC_PLUS : IC_MINUS, x + i * 144 + 16, y + 16, 24, 2.4f, col_rgb(C_TEXT));
		gx_opacity(1);
		if (on) {
			hit(id + i, x + i * 144, y, 56, 56);
		}
	}
	text(F_D24, val, x + 56, y, 88, 56, col_rgb(C_TEXT), GT_CENTER | GT_TNUM);
}

static void field(int id, float x, float y, float w, bool focus) {
	gx_fill_rrect(x, y, w, 56, 12, (struct gx_color){ 0, 0, 0, 0.3f });
	gx_stroke_rrect(x, y, w, 56, 12, 2, focus ? col_accent() : wa(0.2f + 0.1f * st(id)));
	hit(id, x, y, w, 56);
}

static void swatch(float x, float y, float w, float h, float r, uint32_t c) {
	gx_fill_rrect(x - 2, y - 2, w + 4, h + 4, r + 2, wa(0.24f));
	gx_fill_rrect(x, y, w, h, r, col_rgb(c));
}

static void status(float r, float y, float fw, enum gx_icon ic, uint32_t icc, const WCHAR *s, uint32_t sc, const WCHAR *extra) {
	float ew = extra ? tw(F_D20, extra, GT_TNUM) + 8 : 0, t = fminf(tw(F_T20B, s, 0), fw - 28 - ew), x = r - 28 - t - ew;
	gx_icon(ic, x, y + 18, 20, 2.4f, col_rgb(icc));
	text(F_T20B, s, x + 28, y, t + 1, 56, col_rgb(sc), GT_ELLIPSIS);
	if (extra) {
		text(F_D20, extra, x + 36 + t, y, 0, 56, col_rgb(C_TEXT), GT_TNUM);
	}
}

static float sec(float x, float y, float w, float rows, int t, float right) {
	bool f = fade < 1;
	float h = t < 0 ? rows : rows + 64;
	sec_x = x;
	sec_w = w;
	sec_top = y;
	bottom = fmaxf(bottom, y + h);
	dim(false);
	gx_fill_rrect(x, y, w, h, 16, wa(0.06f));
	dim(f);
	if (t < 0) return y;
	wtext(F_T20B, tr((enum str_id)t), x + 24, y, w - 48 - (right > 0 ? right + 16 : 0), 56, col_rgb(C_DIM), 0);
	return y + 56;
}

static void line(float y) {
	if (y <= sec_top) return;
	gx_fill_rect(sec_x, y, sec_w, 2, wa(0.06f));
}

static float rsec(float y, float rows, enum str_id t, int id, bool on) {
	float gw = fit(&b_ghost, tr(S_RESET), 0, 440), cy = sec(384, y, 848, rows, t, gw);
	gx_opacity(on || fade < 1 ? 1 : 0.4f);
	btn(on ? id : W_NONE, &b_ghost, 1224 - gw, y, gw, IC_RESET, 2.2f, tr(S_RESET));
	gx_opacity(1);
	return cy;
}

static bool changed_from(int id) {
	struct cfg d;
	cfg_defaults(&d);
	switch (id) {
	case W_COLOR_RESET:
		return g_cfg.accent != d.accent;
	case W_WATCH_RESET:
		return g_cfg.wrist != d.wrist || g_cfg.watch_size != d.watch_size || g_cfg.watch_angle != d.watch_angle;
	case W_DISPLAY_RESET:
		return g_cfg.clock24 != cfg_clock24() || g_cfg.accent != d.accent || g_cfg.watch_opacity != d.watch_opacity || g_cfg.media != d.media;
	case W_POS_RESET:
		return g_cfg.notif_dist != d.notif_dist || g_cfg.notif_angle != d.notif_angle || g_cfg.notif_hoff != d.notif_hoff || g_cfg.notif_size != d.notif_size;
	case W_DUR_RESET:
		return g_cfg.dur_min != d.dur_min || g_cfg.dur_max != d.dur_max;
	case W_NBEH_RESET:
		return g_cfg.notif_sound != d.notif_sound || g_cfg.notif_volume != d.notif_volume;
	case W_ABEH_RESET:
		return g_cfg.bat_sound != d.bat_sound || g_cfg.bat_volume != d.bat_volume || g_cfg.bat_dnd != d.bat_dnd;
	case W_TIER_RESET:
		return g_cfg.bat_ntiers != d.bat_ntiers || memcmp(g_cfg.bat_tiers, d.bat_tiers, d.bat_ntiers * sizeof(*d.bat_tiers));
	}
	return false;
}

static float ctl(float y, float h) {
	return y + (h - 56) / 2 + 1;
}

static void label_ic(float y, float h, enum str_id t, const WCHAR *sub, float right, enum gx_icon ic, uint32_t icc, uint32_t tc) {
	float x = sec_x + 24, w = right - 16 - x, ix = ic < IC_COUNT ? 28 : 0, ty;
	int n = 1, f = ix > 0 ? F_T20B : F_T20;
	line(y);
	if (sub) {
		gx_measure(fnt[f], sub, w - ix, GT_WRAP | GT_LINES(2) | GT_ELLIPSIS, &n);
		n = n < 1 ? 1 : n;
		ty = y + 1 + (h - 28 - 24.0f * n) / 2;
		text(F_T22B, tr(t), x, ty, w, 28, col_rgb(C_TEXT), GT_ELLIPSIS);
		gx_icon(ic, x, ty + 30, 20, 2.4f, col_rgb(icc));
		text(f, sub, x + ix, ty + 28, w - ix, 24, col_rgb(tc), GT_WRAP | GT_LINES(2) | GT_ELLIPSIS);
	} else {
		text(F_T22B, tr(t), x, y + 2, w, h - 2, col_rgb(C_TEXT), GT_ELLIPSIS);
	}
}

static void label(float y, float h, enum str_id t, const WCHAR *sub, float right) {
	label_ic(y, h, t, sub, right, IC_COUNT, C_DIM, C_DIM);
}

static void swrow(int id, float y, float h, enum str_id t, const WCHAR *sub, bool on) {
	sw(id, SW_X, ctl(y, h), on);
	label(y, h, t, sub, SW_X);
}

static void srow(int id, float y, float h, enum str_id t, const WCHAR *sub, const WCHAR *val, bool mid) {
	text(F_D22, val, CR - tw(F_D22, val, GT_TNUM), y + 2, 0, h - 2, col_rgb(C_TEXT), GT_TNUM);
	slider(id, SL_X, ctl(y, h), SL_W, mid);
	label(y, h, t, sub, SL_X);
}

static void fade_band(float y, bool top) {
	struct gx_stop g[2];
	g[0] = (struct gx_stop){ 0, col_rgba(C_CARD, top ? 1 : 0) };
	g[1] = (struct gx_stop){ 1, col_rgba(C_CARD, top ? 0 : 1) };
	gx_grad_rrect(384, y, 848, 32, 0, 0, y, 0, y + 32, g, 2);
}

static void content(bool on) {
	if (on) {
		gx_clip_push(336, CLIP_Y, PW - 336, PH - CLIP_Y);
		inner = true;
		bottom = 0;
		gx_transform(1, 0, -scroll);
		return;
	}
	gx_transform(1, 0, 0);
	gx_clip_pop();
	inner = false;
	smax = fmaxf(0, bottom + GAP - PH);
	if (scroll > smax) {
		scroll = smax;
		dirty = true;
	}
	if (smax <= 0) return;
	if (scroll > 0) {
		fade_band(CLIP_Y, true);
	}
	if (scroll < smax) {
		fade_band(PH - 32, false);
	}
	gx_fill_rrect(1244, TOP, 8, PH - TOP - GAP, 4, wa(0.06f));
	gx_fill_rrect(1244, TOP + (PH - TOP - GAP) * scroll / (smax + PH), 8, (PH - TOP - GAP) * PH / (smax + PH), 4, wa(0.32f));
}

static void hdr_close(void) {
	btn(W_CLOSE, &b_head, HDR_CLOSE, 24, 64, IC_CLOSE, 2.4f, NULL);
}

static void hdr_title(enum str_id t, float r) {
	float l = 384;
	if (page == PG_COLOR) {
		btn(W_BACK, &b_back, l, 24, 200, IC_CHEVRON_LEFT, 2.4f, tr(S_P_WATCH));
		l += 216;
	}
	text(F_D32, tr(t), l, 24, r - l, 64, col_rgb(C_TEXT), GT_ELLIPSIS);
}

static void chrome(void) {
	static const enum gx_icon ic[PG_NAV] = { IC_SLIDERS, IC_WATCH, IC_CARDS, IC_BELL, IC_BATTERY };
	static const enum str_id nm[PG_NAV] = { S_P_GENERAL, S_P_WATCH, S_P_CARDS, S_P_NOTIFICATIONS, S_P_ALERTS };
	int cur = page == PG_COLOR ? PG_WATCH : page, i;
	float y;
	bool on;
	gx_fill_rrect(0, 0, PW, PH, 24, col_rgb(C_CARD));
	gx_clip_push(0, 0, 336, PH);
	gx_fill_rrect(0, 0, 360, PH, 24, wa(0.04f));
	gx_clip_pop();
	gx_fill_rect(334, 0, 2, PH, wa(0.06f));
	gx_fill_rrect(24, 32, 56, 56, 16, col_accent_soft());
	gx_icon(IC_GHOST, 36, 44, 32, 2, col_accent());
	text(F_D28, tr(S_APP_NAME), 92, 32, 220, 32, col_rgb(C_TEXT), GT_ELLIPSIS);
	text(F_T20, tr(S_CONFIGURATION), 92, 64, 220, 24, col_rgb(C_DIM), GT_ELLIPSIS);
	for (i = 0; i < PG_NAV; i++) {
		y = 120 + i * 80;
		on = i == cur;
		gx_fill_rrect(24, y, 288, 72, 16, wa(on ? 0.12f : 0.06f * st(W_NAV + i)));
		if (on) {
			gx_fill_rrect(24, y + 20, 6, 32, 3, col_accent());
		}
		gx_icon(ic[i], 48, y + 22, 28, 2.2f, col_rgb(on ? C_TEXT : C_DIM));
		wtext(on ? F_T22B : F_T22, tr(nm[i]), 92, y, 204, 72, col_rgb(on ? C_TEXT : C_SOFT), 0);
		hit(W_NAV + i, 24, y, 288, 72);
	}
}

static void modal(float x, float y, float w, float h, enum str_id t) {
	hit(W_SCRIM, 0, 0, PW, PH);
	gx_fill_rrect(0, 0, PW, PH, 24, col_rgba(0x0A0B0E, 0.6f));
	gx_shadow_rrect(x, y, w, h, 24, 48, 24, col_rgba(0, 0.55f));
	gx_fill_rrect(x, y, w, h, 24, col_rgb(0x1E2128));
	gx_stroke_rrect(x, y, w, h, 24, 2, wa(0.08f));
	hit(W_NONE, x, y, w, h);
	text(F_D28, tr(t), x + 24, y + 24, w - 128, 56, col_rgb(C_TEXT), GT_ELLIPSIS);
	gx_fill_rrect(x + w - 80, y + 24, 56, 56, 16, wa(0.1f + 0.06f * st(W_KP_CLOSE)));
	gx_icon(IC_CLOSE, x + w - 64, y + 40, 24, 2.4f, col_rgb(C_TEXT));
	hit(W_KP_CLOSE, x + w - 80, y + 24, 56, 56);
}

static void lang_name(int l, float x, float y, float w, float h, struct gx_color c, struct gx_color sub) {
	const WCHAR *s = lang_native_name(l), *p = wcsstr(s, L" (");
	WCHAR a[48];
	float n;
	if (!p) {
		gx_locale(lang_locale_of(l));
		text(F_T22B, s, x, y, w, h, c, GT_ELLIPSIS);
		gx_locale(NULL);
		return;
	}
	swprintf(a, ARRAYSIZE(a), L"%.*ls", (int)(p - s), s);
	gx_locale(lang_locale_of(l));
	n = tw(F_T22B, a, 0);
	text(F_T22B, a, x, y, fminf(n, w) + 1, h, c, GT_ELLIPSIS);
	text(F_T18, p, x + n, y + gx_baseline(fnt[F_T22B]) - gx_baseline(fnt[F_T18]), w - n, h, sub, GT_ELLIPSIS);
	gx_locale(NULL);
}

static void lang_btn(float x, float y) {
	field(W_LANG, x, y, 400, dd);
	gx_icon(IC_GLOBE, x + 20, y + 16, 24, 2.2f, col_rgb(C_SOFT));
	lang_name(g_cfg.lang, x + 56, y, 296, 56, col_rgb(C_TEXT), col_rgb(C_SOFT));
	gx_icon(IC_CHEVRON_RIGHT, x + 360, y + 16, 24, 2.6f, col_rgb(C_SOFT));
}

static void lang_modal(void) {
	int rows = (LANG_COUNT + LANG_COLS - 1) / LANG_COLS, i;
	float w = LANG_COLS * (LANG_W + 12) - 12 + 48, h = 104 + rows * 72.0f + 16, x = (PW - w) / 2, y = (PH - h) / 2, cx, cy;
	bool on;
	modal(x, y, w, h, S_G_LANGUAGE);
	for (i = 0; i < LANG_COUNT; i++) {
		cx = x + 24 + i % LANG_COLS * (LANG_W + 12);
		cy = y + 104 + i / LANG_COLS * 72.0f;
		on = i == g_cfg.lang;
		gx_fill_rrect(cx, cy, LANG_W, 64, 12, on ? col_accent_soft() : wa(0.05f + 0.06f * st(W_LANG_OPT + i)));
		if (on) {
			gx_stroke_rrect(cx, cy, LANG_W, 64, 12, 2, col_accent_mid());
			gx_icon(IC_CHECK, cx + LANG_W - 44, cy + 20, 24, 3, col_accent());
		}
		lang_name(i, cx + 20, cy, LANG_W - 76, 64, col_rgb(on ? C_TEXT : C_SOFT), col_rgb(C_DIM));
		hit(W_LANG_OPT + i, cx, cy, LANG_W, 64);
	}
}

static void pg_general(void) {
	float y, vw, qw;
	WCHAR version[48];
	swprintf(version, ARRAYSIZE(version), L"Ghostlay %hs%hs", VERSION_PREFIX, VERSION);
	hdr_title(S_P_GENERAL, HDR_CLOSE - 16);
	hdr_close();
	content(true);
	y = sec(384, TOP, 848, 2 * RH, S_G_PREFERENCES, 0);
	lang_btn(CR - 400, ctl(y, RH));
	label(y, RH, S_G_LANGUAGE, tr(S_G_LANGUAGE_SUB), CR - 400);
	swrow(W_AUTOLAUNCH, y + RH, RH, S_G_AUTOLAUNCH, tr(S_G_AUTOLAUNCH_SUB), g_cfg.autolaunch);
	y = sec(384, y + 2 * RH + 8 + GAP, 848, R1 + RH, S_G_ABOUT, 0);
	vw = tw(F_D22, version, GT_TNUM);
	text(F_D22, version, CR - vw, y + 2, 0, R1 - 2, col_rgb(C_SOFT), GT_TNUM);
	label(y, R1, S_G_VERSION, NULL, CR - 320);
	qw = fit(&b_quit, tr(S_G_QUIT), 280, 420);
	btn(W_QUIT, &b_quit, CR - qw, ctl(y + R1, RH), qw, IC_POWER, 2.4f, tr(S_G_QUIT));
	label(y + R1, RH, S_G_QUIT_SECTION, tr(S_G_QUIT_SUB), CR - qw);
}

static void choose(float x, float y) {
	gx_fill_rrect(x, y, 248, 56, 12, wa(0.1f + 0.06f * st(W_CHOOSE)));
	gx_icon(IC_PALETTE, x + 20, y + 16, 24, 2.2f, col_rgb(C_TEXT));
	text(F_T22B, tr(S_WP_CHOOSE), x + 54, y, 150, 56, col_rgb(C_TEXT), GT_ELLIPSIS);
	gx_icon(IC_CHEVRON_RIGHT, x + 212, y + 18, 20, 2.6f, col_rgb(C_DIM));
	hit(W_CHOOSE, x, y, 248, 56);
}

static void pg_watch(void) {
	WCHAR b[64], tb[24], hx[8];
	SYSTEMTIME t;
	float y;
	hdr_title(S_P_WATCH, HDR_CLOSE - 16);
	hdr_close();
	content(true);
	y = rsec(TOP, 3 * RH, S_WP_PLACEMENT, W_WATCH_RESET, changed_from(W_WATCH_RESET));
	seg(W_WRIST, ctl(y, RH), tr(S_WP_LEFT), tr(S_WP_RIGHT), g_cfg.wrist);
	label(y, RH, S_WP_WRIST, tr(S_WP_WRIST_SUB), SEG_X);
	fmt_num(b, 64, g_cfg.watch_size, 0, L"%");
	srow(W_SIZE, y + RH, RH, S_WP_SIZE, tr(S_WP_SIZE_SUB), b, false);
	fmt_num(b, 64, g_cfg.watch_angle, 0, L"°");
	srow(W_ANGLE, y + 2 * RH, RH, S_WP_ANGLE, tr(S_WP_ANGLE_SUB), b, false);
	y = rsec(y + 3 * RH + 8 + GAP, 4 * RH, S_WP_DISPLAY, W_DISPLAY_RESET, changed_from(W_DISPLAY_RESET));
	seg(W_CLOCK, ctl(y, RH), tr(S_WP_12H), tr(S_WP_24H), g_cfg.clock24);
	now_time(&t);
	fmt_time_ampm(tb, 24, &t, g_cfg.clock24);
	swprintf(b, 64, tr(S_WP_PREVIEW), tb);
	label(y, RH, S_WP_TIME_FORMAT, b, SEG_X);
	col_format(hx);
	choose(CR - 248, ctl(y + RH, RH));
	text(F_D22, hx, CR - 264 - tw(F_D22, hx, GT_TNUM), y + RH + 2, 0, RH - 2, col_rgb(C_TEXT), GT_TNUM);
	swatch(SL_X, y + RH + (RH - 40) / 2 + 1, 40, 40, 8, g_cfg.accent);
	label(y + RH, RH, S_WP_ACCENT, tr(S_WP_ACCENT_SUB), SL_X);
	fmt_num(b, 64, g_cfg.watch_opacity, 0, L"%");
	srow(W_OPACITY, y + 2 * RH, RH, S_WP_OPACITY, tr(S_WP_OPACITY_SUB), b, false);
	swrow(W_MEDIA, y + 3 * RH, RH, S_WP_MEDIA, tr(S_WP_MEDIA_SUB), g_cfg.media);
}

static void preview(float x, float y) {
	SYSTEMTIME t;
	WCHAR b[16], d[64], *c;
	float w = 0;
	bool first = !g_cfg.clock24 && lang_ampm_first(g_cfg.lang);
	now_time(&t);
	fmt_time(b, 16, &t, g_cfg.clock24);
	c = wcschr(b, L':');
	*c = 0;
	if (first) {
		w = text(F_D24, fmt_ampm(&t), x, y + 23.5f, 0, 32, col_rgb(C_SOFT), 0) + 8;
	}
	w += text(F_D52, b, x + w, y, 0, 56, col_rgb(C_TEXT), GT_TNUM);
	w += text(F_D52, L":", x + w, y, 0, 56, col_accent(), GT_TNUM);
	w += text(F_D52, c + 1, x + w, y, 0, 56, col_rgb(C_TEXT), GT_TNUM);
	if (!g_cfg.clock24 && !first) {
		text(F_D24, fmt_ampm(&t), x + w + 8, y + 23.5f, 0, 32, col_rgb(C_SOFT), 0);
	}
	fmt_date_wd(d, 64, &t, 1);
	text(F_T20, d, x, y + 60, 240, 24, col_rgb(C_DIM), 0);
	gx_fill_circle(x + 22, y + 122, 22, col_accent());
	gx_icon(IC_PLAY, x + 14, y + 112, 20, 2, col_on(g_cfg.accent));
	gx_fill_rrect(x + 56, y + 118, 184, 8, 4, wa(0.12f));
	gx_clip_push(x + 56, y + 118, 184 * 0.4f, 8);
	gx_fill_rrect(x + 56, y + 118, 184, 8, 4, col_accent());
	gx_clip_pop();
}

static void pg_color(void) {
	WCHAR b[16], hx[8];
	struct gx_stop gs[2];
	float y, a, tx, ty, vw, contrast, cx, cy;
	int i, k;
	bool on = changed_from(W_COLOR_RESET);
	gx_opacity(on ? 1 : 0.4f);
	a = hdr_btn(on ? W_COLOR_RESET : W_NONE, &b_head, IC_RESET, 2.4f, tr(S_C_RESET));
	gx_opacity(1);
	hdr_title(S_WP_ACCENT, a - 16);
	hdr_close();
	content(true);
	y = sec(384, TOP, 392, 452, S_C_WHEEL, 0);
	a = ch * DEG;
	tx = 580 + sinf(a) * cs * (WHEEL / 2);
	ty = 352 - cosf(a) * cs * (WHEEL / 2);
	line(y);
	gx_fill_circle(580, 352, WHEEL / 2 + 2, wa(0.12f));
	if (wheel_ok) {
		gx_bmp_draw(wheel, 420, 192, WHEEL, WHEEL, 0);
	}
	gx_fill_circle(tx, ty, 32, wa(0.1f * st(W_WHEEL)));
	gx_fill_circle(tx, ty, 24, col_rgb(C_INK));
	gx_fill_circle(tx, ty, 22, col_rgb(C_TEXT));
	gx_fill_circle(tx, ty, 18, col_rgb(C_INK));
	gx_fill_circle(tx, ty, 16, col_accent());
	hit(W_WHEEL, 420, 192, WHEEL, WHEEL);
	y += 366;
	line(y);
	fmt_num(b, 16, roundf(cv * 100), 0, L"%");
	vw = tw(F_D22, b, GT_TNUM);
	text(F_T22B, tr(S_C_BRIGHTNESS), 408, y + 2, 328 - vw, 28, col_rgb(C_TEXT), GT_ELLIPSIS);
	text(F_D22, b, 752 - vw, y + 2, 0, 28, col_rgb(C_TEXT), GT_TNUM);
	gs[0] = (struct gx_stop){ 0, col_rgb(0) };
	gs[1] = (struct gx_stop){ 1, col_rgb(col_hsv(ch, cs, 1)) };
	gx_grad_rrect(408, y + 48, 344, 20, 10, 408, 0, 752, 0, gs, 2);
	gx_stroke_rrect(408, y + 48, 344, 20, 10, 2, wa(0.12f));
	thumb(W_BRIGHT, 408 + cv * 344, y + 58);
	hit(W_BRIGHT, 380, y + 30, 400, 56);
	contrast = (col_luma(g_cfg.accent) + 0.05f) / (col_luma(C_CARD) + 0.05f);
	y = sec(800, TOP, 432, 304, S_C_SELECTED, 0);
	line(y);
	swatch(824, y + 18, 96, 168, 16, g_cfg.accent);
	gx_fill_rrect(936, y + 18, 272, 168, 16, col_rgb(C_CARD));
	gx_stroke_rrect(936, y + 18, 272, 168, 16, 2, wa(0.07f));
	preview(952, y + 30);
	if (contrast >= 3) {
		status(1208, y + 178, 384, IC_CHECK_CIRCLE, OK_I, tr(S_C_READABLE), OK_T, NULL);
	} else {
		status(1208, y + 178, 384, IC_WARNING, C_WARN, tr(S_C_LOW_CONTRAST), C_WARN, NULL);
	}
	y += 232;
	col_format(hx);
	field(W_HTML, 1000, ctl(y, 72), 216, kp == KP_HTML);
	gx_fill_rrect(1012, ctl(y, 72) + 12, 32, 32, 8, col_accent());
	text(F_D24, hx, 1056, ctl(y, 72), 0, 56, col_rgb(C_TEXT), GT_TNUM);
	gx_icon(IC_PENCIL, 1176, ctl(y, 72) + 16, 24, 2.2f, col_rgb(C_SOFT));
	label(y, 72, S_C_HTML, NULL, 1000);
	y = sec(800, TOP + 304 + 64 + GAP, 432, 90, S_C_PRESETS, 0);
	line(y);
	for (i = 0; i < PRESETS; i++) {
		cx = 852 + i * 64;
		cy = y + 46;
		k = st(W_PRESET + i);
		if (presets[i] == g_cfg.accent) {
			gx_fill_circle(cx, cy, 28, col_rgb(C_TEXT));
			gx_fill_circle(cx, cy, 25, col_rgb(C_INK));
			gx_fill_circle(cx, cy, 22, col_rgb(presets[i]));
			gx_icon(IC_CHECK, cx - 12, cy - 12, 24, 3, col_on(presets[i]));
		} else {
			gx_fill_circle(cx, cy, 28 + 2.0f * k, wa(0.3f * k));
			gx_fill_circle(cx, cy, 28, col_rgb(presets[i]));
		}
		hit(W_PRESET + i, cx - 28, cy - 28, 56, 56);
	}
}

static void udp_line(float y) {
	WCHAR a[128], ex[32];
	switch (g_cfg.notif_on ? udp.state : UDP_OFF) {
	case UDP_LISTENING:
		swprintf(ex, 32, L"127.0.0.1:%d", udp.port);
		status(CR, y, 440, IC_CHECK_CIRCLE, OK_I, tr(S_NP_LISTENING), OK_T, ex);
		break;
	case UDP_IN_USE:
		swprintf(a, ARRAYSIZE(a), tr(S_NP_PORT_IN_USE), udp.owner);
		status(CR, y, 440, IC_WARNING, C_WARN, udp.owner[0] ? a : tr(S_NP_UDP_ERROR), C_WARN, NULL);
		break;
	case UDP_ERROR:
		status(CR, y, 440, IC_ALERT, C_CRIT, tr(S_NP_UDP_ERROR), C_CRIT_T, NULL);
		break;
	case UDP_STARTING:
		status(CR, y, 440, IC_INFO, C_DIM, tr(S_NP_STARTING), C_DIM, NULL);
		break;
	default:
		status(CR, y, 440, IC_INFO, C_DIM, tr(S_NP_UDP_OFF), C_DIM, NULL);
		break;
	}
}

static void discord_line(float y, float h) {
	const WCHAR *s = tr(S_NP_DISCORD_SUB);
	enum gx_icon ic = IC_COUNT;
	uint32_t icc = C_DIM, tc = C_DIM;
	switch (g_cfg.notif_on ? wn : WN_OFF) {
	case WN_STARTING:
		ic = IC_INFO;
		s = tr(S_NP_STARTING);
		break;
	case WN_ACTIVE:
		ic = IC_CHECK_CIRCLE;
		icc = OK_I;
		tc = OK_T;
		s = tr(S_NP_DISCORD_ACTIVE);
		break;
	case WN_BLOCKED:
		ic = IC_WARNING;
		icc = tc = C_WARN;
		s = tr(S_NP_DISCORD_BLOCKED);
		break;
	case WN_UNAVAILABLE:
		ic = IC_ALERT;
		icc = C_CRIT;
		tc = C_CRIT_T;
		s = tr(S_NP_DISCORD_UNAVAILABLE);
		break;
	}
	label_ic(y, h, S_NP_DISCORD_SHOW, s, SW_X, ic, icc, tc);
}

static float shared_note(float y) {
	gx_fill_rrect(384, y, 848, 48, 12, col_accent_soft());
	gx_icon(IC_INFO, 404, y + 13, 22, 2.2f, col_accent());
	wtext(F_T20, tr(S_CP_SHARED), 438, y, 774, 48, col_rgb(C_TEXT), 0);
	return y + 48 + GAP;
}

static void pg_cards(void) {
	WCHAR b[32];
	float y;
	hdr_title(S_P_CARDS, hdr_btn(W_PREVIEW, previewing ? &b_hacc : &b_head, IC_EYE, 2.2f, tr(S_CP_PREVIEW)) - 16);
	hdr_close();
	content(true);
	y = rsec(shared_note(TOP), 4 * R1, S_CP_POSITION, W_POS_RESET, changed_from(W_POS_RESET));
	fmt_num(b, 32, g_cfg.notif_dist, 2, tr(S_CP_M));
	srow(W_DIST, y, R1, S_CP_DISTANCE, NULL, b, false);
	fmt_num(b, 32, g_cfg.notif_angle, 0, L"°");
	srow(W_HEIGHT, y + R1, R1, S_CP_HEIGHT, NULL, b, false);
	fmt_num(b, 32, roundf(g_cfg.notif_hoff * 100), 0, tr(S_CP_CM));
	srow(W_HOFF, y + 2 * R1, R1, S_CP_HOFF, NULL, b, true);
	fmt_num(b, 32, g_cfg.notif_size, 0, L"%");
	srow(W_NSIZE, y + 3 * R1, R1, S_CP_SIZE, NULL, b, false);
	y = rsec(y + 4 * R1 + 8 + GAP, 2 * R1, S_CP_DURATION, W_DUR_RESET, changed_from(W_DUR_RESET));
	fmt_num(b, 32, g_cfg.dur_min, 0, tr(S_CP_S));
	stepper(W_MIN_DEC, ctl(y, R1), b, CR_DUR_MIN);
	label(y, R1, S_CP_MIN, NULL, CR - 200);
	fmt_num(b, 32, g_cfg.dur_max, 0, tr(S_CP_S));
	stepper(W_MAX_DEC, ctl(y + R1, R1), b, CR_DUR_MAX);
	label(y + R1, R1, S_CP_MAX, NULL, CR - 200);
}

static void pg_notif(void) {
	WCHAR b[32];
	float y, hx;
	bool off = !g_cfg.notif_on, def = g_cfg.udp_port == DEFAULT_PORT;
	dim(off);
	hx = hdr_btn(W_TEST_NOTIF, &b_hacc, IC_BELL, 2.4f, tr(S_NP_SEND_TEST));
	dim(false);
	hdr_title(S_P_NOTIFICATIONS, hx - 16);
	hdr_close();
	content(true);
	y = sec(384, TOP, 848, RH, -1, 0);
	swrow(W_NOTIFS, y, RH, S_NP_SHOW, tr(S_NP_SHOW_SUB), g_cfg.notif_on);
	dim(off);
	y = rsec(y + RH + GAP, 2 * R1, S_BEHAVIOR, W_NBEH_RESET, changed_from(W_NBEH_RESET));
	swrow(W_NSOUND, y, R1, S_NP_NOTIF_SOUND, NULL, g_cfg.notif_sound);
	dim(off || !g_cfg.notif_sound);
	fmt_num(b, 32, g_cfg.notif_volume, 0, L"%");
	srow(W_VOLUME, y + R1, R1, S_VOLUME, NULL, b, false);
	dim(off);
	y = sec(384, y + 2 * R1 + 8 + GAP, 848, RH, S_NP_DISCORD, 0);
	sw(W_DISCORD, SW_X, ctl(y, RH), g_cfg.discord);
	discord_line(y, RH);
	y = sec(384, y + RH + 8 + GAP, 848, 2 * RH, S_NP_EXTERNAL, 440);
	udp_line(y - 56);
	swrow(W_UDP, y, RH, S_NP_RECEIVE, tr(S_NP_RECEIVE_SUB), g_cfg.udp_on);
	dim(off || !g_cfg.udp_on);
	gx_opacity(def && fade == 1 ? 0.4f : 1);
	btn(def ? W_NONE : W_PORT_DEFAULT, &b_small, CR - 240, ctl(y + RH, RH), 240, IC_RESET, 2.2f, tr(S_DEFAULT));
	gx_opacity(1);
	swprintf(b, 32, L"%d", g_cfg.udp_port);
	field(W_PORT, CR - 416, ctl(y + RH, RH), 160, kp == KP_PORT);
	text(F_D24, b, CR - 396, ctl(y + RH, RH), 0, 56, col_rgb(C_TEXT), GT_TNUM);
	gx_icon(IC_PENCIL, CR - 296, ctl(y + RH, RH) + 16, 24, 2.2f, col_rgb(C_SOFT));
	label(y + RH, RH, S_NP_PORT, tr(S_NP_PORT_SUB), CR - 416);
	dim(false);
}

static void dashes(float x, float y, float len, bool vert, struct gx_color c) {
	int n = (int)fmaxf(1, roundf(len / 12)), i;
	float s = len / n, p;
	for (i = 0; i < n; i++) {
		p = i * s + (s - 6) / 2;
		gx_fill_rect(vert ? x : x + p, vert ? y + p : y, vert ? 2 : 6, vert ? 6 : 2, c);
	}
}

static void dashed(float x, float y, float w, float h, float r, struct gx_color c) {
	gx_arc(x + r, y + r, r - 1, 2, 270, 90, c);
	gx_arc(x + w - r, y + r, r - 1, 2, 0, 90, c);
	gx_arc(x + w - r, y + h - r, r - 1, 2, 90, 90, c);
	gx_arc(x + r, y + h - r, r - 1, 2, 180, 90, c);
	dashes(x + r, y, w - 2 * r, false, c);
	dashes(x + r, y + h - 2, w - 2 * r, false, c);
	dashes(x, y + r, h - 2 * r, true, c);
	dashes(x + w - 2, y + r, h - 2 * r, true, c);
}

static float chip(int i, float x, float y) {
	WCHAR b[16];
	bool crit = i == g_cfg.bat_ntiers - 1, one = g_cfg.bat_ntiers < 2, ed = kp == KP_TIER + i;
	uint32_t c = crit ? C_CRIT : C_WARN;
	const float ew = 108, w = 152;
	fmt_num(b, 16, g_cfg.bat_tiers[i], 0, L"%");
	gx_fill_rrect(x, y, w, 56, 8, col_rgba(c, crit ? 0.12f : 0.1f));
	gx_fill_rrect(x, y, ew, 56, 8, wa(0.06f * st(W_TIER + i)));
	gx_fill_rrect(x + ew, y, w - ew, 56, 8, wa(one ? 0 : 0.06f * st(W_TIER_DEL + i)));
	gx_stroke_rrect(x, y, w, 56, 8, ed ? 3 : 2, ed ? col_rgb(C_TEXT) : col_rgb(c));
	text(F_D22, b, x + 16, y, ew - 50, 56, col_rgb(C_TEXT), GT_TNUM | GT_ELLIPSIS);
	gx_icon(IC_PENCIL, x + ew - 32, y + 19, 18, 2.2f, col_rgb(c));
	gx_fill_rect(x + ew, y + 12, 2, 32, col_rgba(c, 0.4f));
	gx_icon(IC_CLOSE, x + ew + 12, y + 18, 20, 2.4f, col_rgba(C_SOFT, one ? 0.3f : 1));
	hit(W_TIER + i, x, y, ew, 56);
	if (!one) {
		hit(W_TIER_DEL + i, x + ew, y, w - ew, 56);
	}
	return w;
}

static void add_btn(float x, float y) {
	gx_fill_rrect(x, y, 56, 56, 8, wa(0.06f * st(W_TIER_ADD)));
	dashed(x, y, 56, 56, 8, kp == KP_TIER + g_cfg.bat_ntiers ? col_accent() : wa(0.4f));
	gx_icon(IC_PLUS, x + 17, y + 17, 22, 2.4f, col_rgb(C_SOFT));
	hit(W_TIER_ADD, x, y, 56, 56);
}

static void legend(float x, float y, float w, enum gx_icon ic, uint32_t icc, enum str_id t, uint32_t tc, enum str_id sub) {
	float n = fminf(tw(F_T22B, tr(t), 0), w - 36), d;
	gx_icon(ic, x, y + 16, 24, 2.4f, col_rgb(icc));
	text(F_T22B, tr(t), x + 36, y + 1, n + 1, 54, col_rgb(tc), GT_ELLIPSIS);
	d = tw(F_T20, L" \u00b7 ", GT_TRAIL);
	text(F_T20, L" \u00b7", x + 36 + n, y + 2, 0, 54, col_rgb(C_DIM), 0);
	text(F_T20, tr(sub), x + 36 + n + d, y + 2, w - 36 - n - d, 54, col_rgb(C_DIM), GT_ELLIPSIS);
}

static void pg_alerts(void) {
	static const enum gx_icon di[DEV_TYPES][2] = { { IC_HEADSET, IC_COUNT }, { IC_CTRL_L, IC_CTRL_R }, { IC_TRACKER, IC_COUNT } };
	static const enum str_id dn[DEV_TYPES] = { S_HEADSET, S_AP_CONTROLLERS, S_AP_TRACKERS };
	WCHAR b[32];
	float y, x, ix;
	bool any = g_cfg.bat_alerts || g_cfg.bat_charge, on;
	int i;
	dim(!any);
	x = hdr_btn(W_TEST_ALERT, &b_hacc, IC_BATTERY, 2.2f, tr(S_AP_TEST));
	dim(false);
	hdr_title(S_P_ALERTS, x - 16);
	hdr_close();
	content(true);
	y = sec(384, TOP, 848, 2 * RH, S_AP_TYPES, 0);
	swrow(W_ALERTS, y, RH, S_N_LOW_BATTERY, tr(S_AP_ALERTS_SUB), g_cfg.bat_alerts);
	swrow(W_CHARGE, y + RH, RH, S_AP_CHARGE, tr(S_AP_CHARGE_SUB), g_cfg.bat_charge);
	dim(!any);
	y = rsec(y + 2 * RH + 8 + GAP, 2 * RH + R1, S_BEHAVIOR, W_ABEH_RESET, changed_from(W_ABEH_RESET));
	swrow(W_ASOUND, y, RH, S_AP_SOUND, tr(S_AP_SOUND_SUB), g_cfg.bat_sound);
	dim(!any || !g_cfg.bat_sound);
	fmt_num(b, 32, g_cfg.bat_volume, 0, L"%");
	srow(W_AVOLUME, y + RH, R1, S_VOLUME, NULL, b, false);
	dim(!any);
	swrow(W_ADND, y + RH + R1, RH, S_AP_DND, tr(S_AP_DND_SUB), g_cfg.bat_dnd);
	dim(false);
	y = rsec(y + 2 * RH + R1 + 8 + GAP, 72 + 56, S_AP_THRESHOLDS, W_TIER_RESET, changed_from(W_TIER_RESET));
	line(y);
	x = CX;
	for (i = 0; i < g_cfg.bat_ntiers; i++) {
		x += chip(i, x, y + 8) + 8;
	}
	if (g_cfg.bat_ntiers < MAX_TIERS) {
		add_btn(x, y + 8);
	}
	y += 72;
	line(y);
	legend(CX, y, 384, IC_WARNING, C_WARN, S_AP_WARNING, C_WARN, S_AP_BELOW);
	legend(CX + 416, y, 384, IC_ALERT, C_CRIT, S_AP_CRITICAL, C_CRIT_T, S_AP_LOWEST);
	dim(!any);
	y = sec(384, y + 56 + 8 + GAP, 848, DEV_TYPES * R1, S_AP_DEVICES, 0);
	for (i = 0; i < DEV_TYPES; i++) {
		on = g_cfg.bat_devices & 1u << i;
		ix = SW_X - 48 - (di[i][1] < IC_COUNT ? 26 : 0);
		line(y + i * R1);
		gx_icon(di[i][0], ix, y + i * R1 + 21, 24, 2.2f, col_rgb(on ? C_SOFT : C_DIM));
		gx_icon(di[i][1], ix + 26, y + i * R1 + 21, 24, 2.2f, col_rgb(on ? C_SOFT : C_DIM));
		text(F_T22B, tr(dn[i]), CX, y + i * R1 + 2, SW_X - 64 - 26 - 16 - CX, R1 - 2, col_rgb(on ? C_TEXT : C_SOFT), GT_ELLIPSIS);
		sw(W_DEV + i, SW_X, ctl(y + i * R1, R1), on);
	}
	dim(false);
}

static int kp_tier(void) {
	return kp - KP_TIER;
}

static bool tier_taken(int v) {
	int i;
	for (i = 0; i < g_cfg.bat_ntiers; i++) {
		if (i != kp_tier() && g_cfg.bat_tiers[i] == v) return true;
	}
	return false;
}

static int tier_default(const struct cfg *d) {
	int v = d->bat_tiers[kp_tier()], i;
	for (i = 0; i < MAX_TIERS && tier_taken(v); i++) {
		v = d->bat_tiers[i];
	}
	return v;
}

static int kp_state(uint32_t *v) {
	if (!kv[0]) return KS_EMPTY;
	if (kp == KP_HTML) return col_parse(kv, v) ? KS_OK : KS_BAD;
	*v = (uint32_t)wcstoul(kv, NULL, 10);
	if (kp == KP_PORT) return *v >= 1024 && *v <= 65535 ? KS_OK : KS_BAD;
	if (*v < TIER_MIN || *v > TIER_MAX) return KS_BAD;
	return tier_taken((int)*v) ? KS_TAKEN : KS_OK;
}

static void pad_btn(int id, float x, float y, float w, const WCHAR *s, enum gx_icon ic, bool acc) {
	int k = st(id), f = ic < IC_COUNT ? F_T22B : F_D30;
	float isz = ic < IC_COUNT ? 28 : 0, g = s[0] && isz > 0 ? 12 : 0, t = f == F_D30 ? tw(f, s, 0) : fitw(f, s, w - 32 - isz - g), cx = x + (w - isz - g - t) / 2;
	struct gx_color fg = acc ? col_on(g_cfg.accent) : col_rgb(C_TEXT);
	gx_fill_rrect(x, y, w, 72, 14, acc ? tint(col_accent(), k) : wa(0.08f + 0.06f * k));
	gx_icon(ic, cx, y + 22, 28, 2.2f, fg);
	if (f == F_D30) {
		text(f, s, cx, y, 0, 72, fg, 0);
	} else {
		wtext(f, s, cx + isz + g, y, t + 1, 72, fg, GT_CENTER);
	}
	hit(id, x, y, w, 72);
}

static void keypad(void) {
	static const char np[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, KEY_BS, 0, KEY_CLR };
	bool hex = kp == KP_HTML, wide;
	uint32_t v = 0;
	int cols = hex ? 4 : 3, rows = hex ? 5 : 4, s = kp_state(&v), i, k;
	float kw = hex ? 128 : 160, gw = cols * (kw + 12) - 12, w = gw + 48, h = rows * 84 + 320.0f, x = 808 - w / 2, y = (PH - h) / 2, half = (gw - 12) / 2, tx = x + 48;
	struct gx_color hc = col_rgb(s >= KS_BAD ? C_WARN : C_DIM);
	WCHAR d[2], hi[16], hint[32];
	modal(x, y, w, h, hex ? S_C_HTML : kp == KP_PORT ? S_NP_PORT : kp_tier() == g_cfg.bat_ntiers ? S_AP_ADD : S_KP_THRESHOLD);
	gx_fill_rrect(x + 24, y + 96, gw, 72, 14, col_rgba(0, 0.3f));
	gx_stroke_rrect(x + 24, y + 96, gw, 72, 14, 2, col_accent_mid());
	if (hex) {
		tx += text(F_D40, L"#", tx, y + 96, 0, 72, col_rgb(C_DIM), 0);
	}
	tx += text(F_D40, kv, tx, y + 96, 0, 72, col_rgb(fresh ? C_DIM : C_TEXT), GT_TNUM);
	gx_fill_rrect(tx + 4, y + 110, 3, 44, 1.5f, col_accent());
	if (kp >= KP_TIER) {
		text(F_D40, L"%", tx + 16, y + 96, 0, 72, col_rgb(C_DIM), 0);
	}
	if (hex && s == KS_OK) {
		swatch(x + gw - 32, y + 112, 40, 40, 10, v);
	}
	gx_icon(s >= KS_BAD ? IC_WARNING : IC_INFO, x + 24, y + 180, 20, 2.2f, hc);
	fmt_num(hi, 16, TIER_MAX, 0, L"%");
	swprintf(hint, 32, L"%d \u2013 %ls", TIER_MIN, hi);
	text(F_T20, s == KS_TAKEN ? tr(S_KP_TAKEN) : hex ? tr(S_KP_HEX_HINT) : kp == KP_PORT ? tr(S_KP_PORT_HINT) : hint, x + 52, y + 176, gw - 28, 28, hc, GT_ELLIPSIS);
	for (i = 0; i < (hex ? 18 : 12); i++) {
		k = hex ? i : np[i];
		wide = i >= 16;
		d[0] = k < KEY_BS ? hexd[k] : 0;
		d[1] = 0;
		pad_btn(W_KEY + k, x + 24 + (wide ? (i - 16) * (half + 12) : i % cols * (kw + 12)), y + 220 + i / cols * 84, wide ? half : kw, k == KEY_CLR ? hex ? tr(S_KP_CLEAR) : L"" : d, k == KEY_BS ? IC_BACKSPACE : k == KEY_CLR ? IC_TRASH : IC_COUNT, false);
	}
	pad_btn(W_KP_DEF, x + 24, y + 224 + rows * 84, half, tr(S_DEFAULT), IC_RESET, false);
	gx_opacity(s == KS_OK ? 1 : 0.4f);
	pad_btn(s == KS_OK ? W_KP_OK : W_NONE, x + 36 + half, y + 224 + rows * 84, half, tr(S_KP_OK), IC_CHECK, true);
	gx_opacity(1);
}

static void draw(void) {
	dirty = false;
	seen_gen = g_cfg_gen;
	if (page == PG_COLOR && !wheel_done) {
		wheel_done = true;
		wheel_ok = bake();
	}
	if (page == PG_NOTIF) {
		read_status();
	}
	nhit = 0;
	fade = 1;
	if (!gx_begin(tex)) {
		dirty = true;
		return;
	}
	chrome();
	switch (page) {
	case PG_GENERAL:
		pg_general();
		break;
	case PG_WATCH:
		pg_watch();
		break;
	case PG_CARDS:
		pg_cards();
		break;
	case PG_NOTIF:
		pg_notif();
		break;
	case PG_ALERTS:
		pg_alerts();
		break;
	default:
		pg_color();
		break;
	}
	content(false);
	gx_stroke_rrect(0, 0, PW, PH, 24, 2, wa(0.07f));
	if (dd) {
		lang_modal();
	}
	if (kp) {
		keypad();
	}
	if (gx_end()) {
		ovl_texture(&ovl, tex);
	} else {
		dirty = true;
	}
}

static void draw_grab(void) {
	const WCHAR *s;
	float w, x;
	int i;
	gdirty = false;
	glang = g_cfg.lang;
	gacc = g_cfg.accent;
	if (!gx_begin(gtex)) {
		gdirty = true;
		return;
	}
	if (drag || ghover) {
		s = tr(S_P_GRAB_HINT);
		w = fminf(448, tw(F_T20, s, 0) + 56);
		x = 448 - w;
		gx_fill_rrect(x, 4, w, 48, 8, col_rgb(C_CARD));
		gx_stroke_rrect(x, 4, w, 48, 8, 2, wa(0.07f));
		gx_icon(IC_MOVE, x + 12, 18, 20, 2.2f, col_rgb(C_TEXT));
		text(F_T20, s, x + 40, 4, w - 56, 48, col_rgb(C_SOFT), GT_ELLIPSIS);
	}
	if (drag) {
		gx_fill_rrect(BAR_X, 0, 240, 56, 16, col_rgb(C_CARD));
		gx_fill_rrect(BAR_X, 0, 240, 56, 16, col_accent_soft());
		gx_shadow_rrect(BAR_X + 16, 16, 208, 24, 12, 16, 0, col_accent_mid());
		gx_fill_rrect(BAR_X + 17, 17, 206, 22, 11, col_rgb(C_TEXT));
		gx_fill_rrect(BAR_X + 20, 20, 200, 16, 8, col_accent());
	} else {
		gx_fill_rrect(BAR_X, 0, 240, 56, 16, col_rgb(C_CARD));
		gx_stroke_rrect(BAR_X, 0, 240, 56, 16, 2, wa(0.07f));
		gx_fill_rrect(BAR_X + 20, 20, 200, 16, 8, ghover ? col_accent() : col_rgb(C_DIM));
	}
	for (i = 0; i < 5; i++) {
		gx_fill_circle(BAR_X + 104 + 8 * i, 28, 2.5f, col_rgb(C_INK));
	}
	if (gx_end()) {
		ovl_texture(&grab, gtex);
	} else {
		gdirty = true;
	}
}

static void place(void) {
	HmdMatrix34_t g = m34_mul(&xf, &grab_local);
	ovl_abs(&ovl, &xf);
	ovl_abs(&grab, &g);
}

static void place_front(void) {
	const HmdMatrix34_t *h = vr_pose(0);
	struct v3 eye = h ? m34_pos(h) : v3(0, 1.6f, 0), f = v3(0, 0, -1), fw, p;
	if (h) {
		fw = v3_mul(m34_col(h, 2), -1);
		f = v3_add(fw, v3_mul(m34_col(h, 1), fw.y > 0 ? -1.0f : 1.0f));
	}
	f.y = 0;
	f = v3_len(f) > 0.05f ? v3_norm(f) : v3(0, 0, -1);
	p = v3_add(eye, v3_mul(f, 1.0f));
	p.y += 0.05f;
	xf = m34_look(p, eye, v3(0, 1, 0));
	place();
}

static void release(void) {
	ovl_clear(&ovl);
	ovl_clear(&grab);
	gx_bmp_free(wheel);
	gx_tex_free(tex);
	gx_tex_free(gtex);
	wheel = NULL;
	tex = gtex = NULL;
	wheel_done = wheel_ok = false;
	nhit = 0;
}

static void panel_show(bool on) {
	if (on == is_open) return;
	if (!on) {
		is_open = dd = drag = ghover = stick = false;
		scroll = 0;
		laser_stick(&lt_panel, false);
		ovl_show(&ovl, false);
		ovl_show(&grab, false);
		kp = KP_NONE;
		release();
		return;
	}
	if (!ovl.h || !grab.h) return;
	tex = gx_tex_new(PW, PH);
	gtex = gx_tex_new(GW, GH);
	if (!tex || !gtex) {
		glog("panel: cannot create its textures");
		release();
		return;
	}
	is_open = true;
	hover = active = W_NONE;
	mx = my = -1;
	gfx_gen = g_gfx_gen;
	sync_hsv();
	place_front();
	draw();
	draw_grab();
	ovl_show(&ovl, true);
	ovl_show(&grab, true);
}

static void kp_open(int f, uint32_t v) {
	kp = f;
	kv[0] = 0;
	fresh = true;
	if (f == KP_HTML || v) {
		swprintf(kv, ARRAYSIZE(kv), f == KP_HTML ? L"%06X" : L"%u", v);
	}
}

static void kp_key(int id) {
	size_t n;
	if (fresh && id < W_KEY_BS) {
		kv[0] = 0;
	}
	fresh = false;
	n = wcslen(kv);
	if (id == W_KEY_BS) {
		kv[n ? n - 1 : 0] = 0;
	} else if (id == W_KEY_CLR) {
		kv[0] = 0;
	} else if (n < (size_t)(kp == KP_HTML ? 6 : kp == KP_PORT ? 5 : 2) && (n || id > W_KEY || kp == KP_HTML)) {
		kv[n] = hexd[id - W_KEY];
		kv[n + 1] = 0;
	}
}

static void kp_ok(void) {
	uint32_t v = 0;
	int i = kp_tier();
	if (kp_state(&v) != KS_OK) return;
	if (kp == KP_HTML) {
		set_accent(v);
		sync_hsv();
	} else if (kp == KP_PORT) {
		set_i(&g_cfg.udp_port, (int)v);
	} else if (i == g_cfg.bat_ntiers || g_cfg.bat_tiers[i] != (int)v) {
		g_cfg.bat_tiers[i] = (int)v;
		g_cfg.bat_ntiers += i == g_cfg.bat_ntiers;
		cfg_clamp(&g_cfg);
		changed();
	}
	kp = KP_NONE;
}

static void click(int id) {
	struct cfg d;
	int i;
	cfg_defaults(&d);
	if (id >= W_NAV && id < W_NAV + PG_NAV) {
		page = id - W_NAV;
		scroll = 0;
		return;
	}
	if (id >= W_LANG_OPT && id < W_LANG_OPT + LANG_COUNT) {
		dd = false;
		set_i(&g_cfg.lang, id - W_LANG_OPT);
		return;
	}
	if (id >= W_PRESET && id < W_PRESET + PRESETS) {
		set_accent(presets[id - W_PRESET]);
		sync_hsv();
		return;
	}
	if (id >= W_TIER && id < W_TIER + MAX_TIERS) {
		kp_open(KP_TIER + id - W_TIER, (uint32_t)g_cfg.bat_tiers[id - W_TIER]);
		return;
	}
	if (id >= W_KEY && id <= W_KEY_CLR) {
		kp_key(id);
		return;
	}
	if (id >= W_TIER_DEL && id < W_TIER_DEL + MAX_TIERS) {
		i = id - W_TIER_DEL;
		if (g_cfg.bat_ntiers < 2 || i >= g_cfg.bat_ntiers) return;
		memmove(&g_cfg.bat_tiers[i], &g_cfg.bat_tiers[i + 1], (MAX_TIERS - 1 - i) * sizeof(*g_cfg.bat_tiers));
		g_cfg.bat_ntiers--;
		changed();
		return;
	}
	if (id >= W_DEV && id < W_DEV + DEV_TYPES) {
		g_cfg.bat_devices ^= 1u << (id - W_DEV);
		changed();
		return;
	}
	switch (id) {
	case W_CLOSE:
		panel_show(false);
		break;
	case W_BACK:
		page = PG_WATCH;
		scroll = 0;
		break;
	case W_SCRIM:
	case W_KP_CLOSE:
		dd = false;
		kp = KP_NONE;
		break;
	case W_KP_DEF:
		kp_open(kp, kp == KP_HTML ? d.accent : kp == KP_PORT ? (uint32_t)d.udp_port : (uint32_t)tier_default(&d));
		break;
	case W_KP_OK:
		kp_ok();
		break;
	case W_LANG:
		dd = !dd;
		break;
	case W_AUTOLAUNCH:
		flip(&g_cfg.autolaunch);
		break;
	case W_QUIT:
		app_quit();
		break;
	case W_WRIST:
	case W_WRIST_R:
		set_i(&g_cfg.wrist, id - W_WRIST);
		break;
	case W_CLOCK:
	case W_CLOCK24:
		set_b(&g_cfg.clock24, id == W_CLOCK24);
		break;
	case W_CHOOSE:
		page = PG_COLOR;
		scroll = 0;
		sync_hsv();
		break;
	case W_MEDIA:
		flip(&g_cfg.media);
		break;
	case W_HTML:
		kp_open(KP_HTML, g_cfg.accent);
		break;
	case W_COLOR_RESET:
		set_accent(d.accent);
		sync_hsv();
		break;
	case W_TEST_NOTIF:
		notif_test();
		break;
	case W_PREVIEW:
		previewing = !previewing;
		notif_preview(previewing);
		break;
	case W_WATCH_RESET:
		set_i(&g_cfg.wrist, d.wrist);
		set_i(&g_cfg.watch_size, d.watch_size);
		set_i(&g_cfg.watch_angle, d.watch_angle);
		break;
	case W_DISPLAY_RESET:
		set_b(&g_cfg.clock24, cfg_clock24());
		set_accent(d.accent);
		sync_hsv();
		set_i(&g_cfg.watch_opacity, d.watch_opacity);
		set_b(&g_cfg.media, d.media);
		break;
	case W_DUR_RESET:
		set_i(&g_cfg.dur_min, d.dur_min);
		set_i(&g_cfg.dur_max, d.dur_max);
		break;
	case W_NBEH_RESET:
		set_b(&g_cfg.notif_sound, d.notif_sound);
		set_i(&g_cfg.notif_volume, d.notif_volume);
		break;
	case W_ABEH_RESET:
		set_b(&g_cfg.bat_sound, d.bat_sound);
		set_i(&g_cfg.bat_volume, d.bat_volume);
		set_b(&g_cfg.bat_dnd, d.bat_dnd);
		break;
	case W_TIER_RESET:
		g_cfg.bat_ntiers = d.bat_ntiers;
		memcpy(g_cfg.bat_tiers, d.bat_tiers, sizeof(g_cfg.bat_tiers));
		changed();
		break;
	case W_POS_RESET:
		set_f(&g_cfg.notif_dist, d.notif_dist);
		set_i(&g_cfg.notif_angle, d.notif_angle);
		set_f(&g_cfg.notif_hoff, d.notif_hoff);
		set_i(&g_cfg.notif_size, d.notif_size);
		break;
	case W_MIN_DEC:
	case W_MIN_INC:
		set_r(CR_DUR_MIN, g_cfg.dur_min + (id == W_MIN_INC ? 1 : -1));
		set_i(&g_cfg.dur_max, g_cfg.dur_max < g_cfg.dur_min ? g_cfg.dur_min : g_cfg.dur_max);
		break;
	case W_MAX_DEC:
	case W_MAX_INC:
		set_r(CR_DUR_MAX, g_cfg.dur_max + (id == W_MAX_INC ? 1 : -1));
		set_i(&g_cfg.dur_min, g_cfg.dur_min > g_cfg.dur_max ? g_cfg.dur_max : g_cfg.dur_min);
		break;
	case W_NSOUND:
		flip(&g_cfg.notif_sound);
		break;
	case W_UDP:
		flip(&g_cfg.udp_on);
		break;
	case W_PORT:
		kp_open(KP_PORT, (uint32_t)g_cfg.udp_port);
		break;
	case W_DISCORD:
		flip(&g_cfg.discord);
		break;
	case W_NOTIFS:
		flip(&g_cfg.notif_on);
		break;
	case W_PORT_DEFAULT:
		set_i(&g_cfg.udp_port, d.udp_port);
		break;
	case W_TEST_ALERT:
		battery_test_alert();
		break;
	case W_ALERTS:
		flip(&g_cfg.bat_alerts);
		break;
	case W_ASOUND:
		flip(&g_cfg.bat_sound);
		break;
	case W_ADND:
		flip(&g_cfg.bat_dnd);
		break;
	case W_CHARGE:
		flip(&g_cfg.bat_charge);
		break;
	case W_TIER_ADD:
		kp_open(KP_TIER + g_cfg.bat_ntiers, 0);
		break;
	}
}

static void slide(int id, float x, float y) {
	const struct hit *h = hit_find(id);
	float dx, dy, a, nh, ns, p, o, t;
	int r = range_of(id);
	if (!h) return;
	if (id == W_WHEEL) {
		dx = x - h->x - h->w / 2;
		dy = y - h->y - h->h / 2;
		a = atan2f(dx, -dy) * (180 / PI_F);
		nh = a < 0 ? a + 360 : a;
		ns = fminf(1, sqrtf(dx * dx + dy * dy) / (h->w / 2));
		p = nh * DEG;
		o = ch * DEG;
		if (lroundf(sinf(p) * ns * (h->w / 2)) != lroundf(sinf(o) * cs * (h->w / 2)) || lroundf(cosf(p) * ns * (h->w / 2)) != lroundf(cosf(o) * cs * (h->w / 2)) || col_hsv(nh, ns, 1) != col_hsv(ch, cs, 1)) {
			dirty = true;
		}
		ch = nh;
		cs = ns;
		set_accent(col_hsv(ch, cs, cv));
		return;
	}
	t = fmaxf(0, fminf(1, (x - h->x - 28) / (h->w - 56)));
	if (r >= 0) {
		set_r(r, cfg_snap(r, t));
		return;
	}
	if (lroundf(t * (h->w - 56)) != lroundf(cv * (h->w - 56)) || lroundf(t * 100) != lroundf(cv * 100)) {
		dirty = true;
	}
	cv = t;
	set_accent(col_hsv(ch, cs, cv));
}

static void mouse_move(float x, float y) {
	int h;
	mx = x;
	my = y;
	if (is_slider(active)) {
		slide(active, x, y);
		return;
	}
	h = hit_at(x, y);
	if (h != hover) {
		hover = h;
		dirty = true;
	}
}

static void mouse_down(float x, float y) {
	mx = x;
	my = y;
	hover = active = hit_at(x, y);
	dirty = true;
	if (is_slider(active)) {
		slide(active, x, y);
	}
}

static void mouse_up(void) {
	int a = active;
	active = W_NONE;
	dirty = true;
	if (!a || is_slider(a) || hit_at(mx, my) != a) return;
	click(a);
}

static int input(struct laser_target *t, int ev, float x, float y) {
	bool bar = t == &lt_grab;
	switch (ev) {
	case LE_PASS:
		return bar && (x < BAR_X || x >= BAR_X + 240);
	case LE_MOVE:
	case LE_LEAVE:
		if (bar && ghover != (ev == LE_MOVE)) {
			ghover = ev == LE_MOVE;
			gdirty = true;
		} else if (!bar && ev == LE_MOVE) {
			mouse_move(x, y);
		} else if (!bar) {
			mx = my = -1;
			dirty |= hover != W_NONE;
			hover = W_NONE;
		}
		break;
	case LE_DOWN:
		if (bar) return LR_GRAB;
		mouse_down(x, y);
		break;
	case LE_UP:
		if (bar) return 0;
		mx = x;
		my = y;
		mouse_up();
		break;
	case LE_GRAB:
	case LE_DROP:
		drag = ev == LE_GRAB;
		gdirty = true;
		break;
	case LE_PLACE:
		place();
		break;
	}
	return 0;
}

void panel_init(void) {
	fonts();
	if (!ovl_create(&ovl, GL_APP_KEY ".panel", "Ghostlay configuration")) return;
	ovl_width(&ovl, PANEL_M);
	ovl_curvature(&ovl, 0.08f);
	if (!ovl_create(&grab, GL_APP_KEY ".grab", "Ghostlay grab bar")) return;
	ovl_width(&grab, GW * MPX);
	lt_panel = (struct laser_target){ &ovl, PW, PH, &xf, input, -1 };
	lt_grab = (struct laser_target){ &grab, GW, GH, &xf, input, -1 };
	laser_add(&lt_panel);
	laser_add(&lt_grab);
}

void panel_shutdown(void) {
	panel_show(false);
	ovl_destroy(&grab);
	ovl_destroy(&ovl);
}

void panel_toggle(void) {
	panel_show(!is_open);
}

static bool scroll_step(float dt) {
	float sx, sy, v, p;
	laser_stick(&lt_panel, smax > 0 && !drag && !dd && !kp);
	laser_stick_pos(&lt_panel, &sx, &sy);
	v = laser_stick_rate(sx, sy, &stick, SCROLL_MIN, SCROLL_V);
	if (v == 0) return false;
	p = clampf(scroll + v * dt, 0, smax);
	if (p != scroll) {
		scroll = p;
		dirty = true;
	}
	return true;
}

bool panel_update(double dt) {
	SYSTEMTIME t;
	struct udp_status u;
	bool moving;
	int h;
	if (previewing && (!is_open || page != PG_CARDS)) {
		previewing = false;
		notif_preview(false);
	}
	if (!is_open) return false;
	moving = scroll_step((float)dt);
	if (gfx_gen != g_gfx_gen) {
		gfx_gen = g_gfx_gen;
		wheel_done = false;
		dirty = gdirty = true;
	}
	dirty |= seen_gen != g_cfg_gen;
	if (page == PG_WATCH || page == PG_COLOR) {
		GetLocalTime(&t);
		dirty |= t.wMinute != minute;
	}
	if (page == PG_NOTIF) {
		udp_status(&u);
		dirty |= u.state != udp.state || u.port != udp.port || wcscmp(u.owner, udp.owner) || winnotif_status() != wn;
	}
	gdirty |= (drag || ghover) && (glang != g_cfg.lang || gacc != g_cfg.accent);
	if (dirty) {
		draw();
		h = active ? hover : hit_at(mx, my);
		dirty |= h != hover;
		hover = h;
	}
	if (gdirty) {
		draw_grab();
	}
	return moving;
}

#ifdef GL_TESTS
static int shot(const WCHAR *dir, const WCHAR *name, bool end) {
	WCHAR p[MAX_PATH];
	scroll = 0;
	draw();
	if (end && smax > 0) {
		scroll = smax;
		draw();
	}
	if (!dir) return 0;
	swprintf(p, MAX_PATH, L"%ls\\panel-%ls.png", dir, name);
	return gx_save_png(tex, p);
}

static void guard_pass(void) {
	static const int pages[] = { PG_GENERAL, PG_WATCH, PG_COLOR, PG_CARDS, PG_NOTIF, PG_ALERTS }, udps[] = { UDP_OFF, UDP_STARTING, UDP_IN_USE, UDP_ERROR }, wns[] = { WN_STARTING, WN_BLOCKED, WN_UNAVAILABLE };
	static const struct { int page, w; } opens[] = { { PG_GENERAL, W_LANG }, { PG_NOTIF, W_PORT }, { PG_COLOR, W_HTML }, { PG_ALERTS, W_TIER }, { PG_ALERTS, W_TIER_ADD } };
	uint32_t acc = g_cfg.accent;
	int l, i;
	gx_guard = true;
	wcscpy(udp.owner, L"OVR Toolkit");
	for (l = 0; l < LANG_COUNT; l++) {
		g_cfg.lang = l;
		g_cfg.notif_on = true;
		for (i = 0; i < (int)ARRAYSIZE(pages); i++) {
			page = pages[i];
			shot(NULL, NULL, false);
		}
		ghover = true;
		draw_grab();
		ghover = false;
		page = PG_NOTIF;
		for (i = 0; i < (int)ARRAYSIZE(udps); i++) {
			udp.state = udps[i];
			wn = wns[i % (int)ARRAYSIZE(wns)];
			shot(NULL, NULL, false);
		}
		udp.state = UDP_LISTENING;
		wn = WN_ACTIVE;
		page = PG_COLOR;
		g_cfg.accent = 0x303030;
		sync_hsv();
		shot(NULL, NULL, false);
		g_cfg.accent = acc;
		sync_hsv();
		for (i = 0; i < (int)ARRAYSIZE(opens); i++) {
			page = opens[i].page;
			click(opens[i].w);
			shot(NULL, NULL, false);
			dd = false;
			kp = KP_NONE;
		}
		page = PG_ALERTS;
		click(W_TIER + 1);
		swprintf(kv, ARRAYSIZE(kv), L"%d", g_cfg.bat_tiers[0]);
		fresh = false;
		shot(NULL, NULL, false);
		kp = KP_NONE;
		page = PG_NOTIF;
		g_cfg.notif_on = false;
		shot(NULL, NULL, false);
	}
	udp.owner[0] = 0;
	gx_guard = false;
}

int panel_render_samples(const WCHAR *dir) {
	static const struct { int page, lang, w, ds; bool end; const WCHAR *name; } s[] = {
		{ PG_GENERAL, LANG_EN, 0, WN_ACTIVE, false, L"general" }, { PG_GENERAL, LANG_EN, W_LANG, WN_ACTIVE, false, L"language" }, { PG_WATCH, LANG_EN, 0, WN_ACTIVE, false, L"watch" }, { PG_WATCH, LANG_EN, 0, WN_ACTIVE, true, L"watch-end" }, { PG_COLOR, LANG_EN, 0, WN_ACTIVE, false, L"colour" },
		{ PG_CARDS, LANG_EN, 0, WN_ACTIVE, false, L"cards" }, { PG_CARDS, LANG_FR, 0, WN_ACTIVE, false, L"cards-fr" }, { PG_CARDS, LANG_DE, 0, WN_ACTIVE, false, L"cards-de" }, { PG_CARDS, LANG_JA, 0, WN_ACTIVE, false, L"cards-ja" },
		{ PG_NOTIF, LANG_EN, 0, WN_ACTIVE, false, L"notifications" }, { PG_NOTIF, LANG_EN, 0, WN_ACTIVE, true, L"notifications-end" }, { PG_ALERTS, LANG_EN, 0, WN_ACTIVE, false, L"alerts" }, { PG_ALERTS, LANG_EN, 0, WN_ACTIVE, true, L"alerts-end" },
		{ PG_GENERAL, LANG_FR, W_LANG, WN_ACTIVE, false, L"language-fr" }, { PG_WATCH, LANG_FR, 0, WN_ACTIVE, false, L"watch-fr" }, { PG_COLOR, LANG_FR, 0, WN_ACTIVE, false, L"colour-fr" }, { PG_NOTIF, LANG_FR, 0, WN_ACTIVE, true, L"notifications-fr" }, { PG_ALERTS, LANG_FR, 0, WN_ACTIVE, false, L"alerts-fr" },
		{ PG_NOTIF, LANG_EN, W_PORT, WN_ACTIVE, false, L"keypad-port" }, { PG_COLOR, LANG_EN, W_HTML, WN_ACTIVE, false, L"keypad-hex" }, { PG_ALERTS, LANG_FR, W_TIER + 1, WN_ACTIVE, false, L"keypad-tier-fr" },
		{ PG_NOTIF, LANG_FR, 0, WN_BLOCKED, true, L"notifications-discord-blocked-fr" }, { PG_NOTIF, LANG_FR, 0, WN_UNAVAILABLE, true, L"notifications-discord-unavailable-fr" }, { PG_NOTIF, LANG_EN, 0, WN_OFF, true, L"notifications-discord-off" },
		{ PG_NOTIF, LANG_EN, W_NOTIFS, WN_ACTIVE, false, L"notifications-off" }, { PG_NOTIF, LANG_FR, W_NOTIFS, WN_ACTIVE, false, L"notifications-off-fr" }, { PG_ALERTS, LANG_EN, W_ALERTS, WN_ACTIVE, false, L"alerts-off" }, { PG_ALERTS, LANG_FR, W_ALERTS, WN_ACTIVE, false, L"alerts-off-fr" }, { PG_ALERTS, LANG_EN, W_CHARGE, WN_ACTIVE, true, L"alerts-charge-only" },
		{ PG_GENERAL, LANG_DE, W_LANG, WN_ACTIVE, false, L"language-de" }, { PG_WATCH, LANG_DE, 0, WN_ACTIVE, false, L"watch-de" }, { PG_NOTIF, LANG_DE, 0, WN_ACTIVE, false, L"notifications-de" }, { PG_ALERTS, LANG_DE, 0, WN_ACTIVE, false, L"alerts-de" },
		{ PG_GENERAL, LANG_JA, 0, WN_ACTIVE, false, L"general-ja" }, { PG_WATCH, LANG_JA, 0, WN_ACTIVE, false, L"watch-ja" }, { PG_NOTIF, LANG_JA, 0, WN_ACTIVE, true, L"notifications-ja" }, { PG_ALERTS, LANG_JA, 0, WN_ACTIVE, false, L"alerts-ja" },
		{ PG_GENERAL, LANG_RU, 0, WN_ACTIVE, false, L"general-ru" }, { PG_WATCH, LANG_RU, 0, WN_ACTIVE, true, L"watch-ru" }, { PG_NOTIF, LANG_RU, 0, WN_ACTIVE, false, L"notifications-ru" }, { PG_ALERTS, LANG_RU, W_TIER_ADD, WN_ACTIVE, false, L"keypad-add-ru" },
	};
	struct cfg saved = g_cfg;
	WCHAR p[MAX_PATH];
	int n = 0, i;
	fonts();
	tex = gx_tex_new(PW, PH);
	gtex = gx_tex_new(GW, GH);
	sample = true;
	g_cfg.notif_volume = 50;
	g_cfg.bat_devices = BDEV_HMD | BDEV_CTRL;
	udp = (struct udp_status){ UDP_LISTENING, DEFAULT_PORT, { 0 } };
	for (i = 0; tex && i < (int)ARRAYSIZE(s); i++) {
		page = s[i].page;
		g_cfg.lang = s[i].lang;
		wn = s[i].ds;
		g_cfg.discord = wn != WN_OFF;
		g_cfg.notif_on = s[i].w != W_NOTIFS;
		g_cfg.bat_alerts = s[i].w != W_ALERTS && s[i].w != W_CHARGE;
		g_cfg.bat_charge = s[i].w == W_CHARGE;
		dd = false;
		kp = KP_NONE;
		sync_hsv();
		if (s[i].w && g_cfg.notif_on && g_cfg.bat_alerts) {
			click(s[i].w);
		}
		n += shot(dir, s[i].name, s[i].end);
	}
	dd = false;
	kp = KP_NONE;
	g_cfg.discord = true;
	if (tex) {
		guard_pass();
	}
	g_cfg.lang = LANG_EN;
	for (i = 0; gtex && i < 2; i++) {
		ghover = !i;
		drag = i;
		draw_grab();
		swprintf(p, MAX_PATH, L"%ls\\panel-grab-%ls.png", dir, i ? L"held" : L"hover");
		n += gx_save_png(gtex, p);
	}
	release();
	g_cfg = saved;
	sample = dd = drag = ghover = false;
	page = PG_GENERAL;
	kp = KP_NONE;
	scroll = smax = 0;
	return n;
}

int panel_selftest(void) {
	struct cfg saved = g_cfg;
	int fail = 0;
	bool ok;
	cfg_defaults(&g_cfg);
	if (changed_from(W_TIER_RESET)) {
		glog("panel: thresholds reset is active at the defaults");
		fail++;
	}
	g_cfg.bat_ntiers = 2;
	g_cfg.bat_tiers[0] = 40;
	g_cfg.bat_tiers[1] = 35;
	if (!changed_from(W_TIER_RESET)) {
		glog("panel: thresholds reset is inactive after a change");
		fail++;
	}
	click(W_TIER);
	click(W_KP_DEF);
	if (wcscmp(kv, L"25")) {
		glog("panel: default for a taken threshold is %ls, expected 25", kv);
		fail++;
	}
	kp_open(KP_PORT, 0);
	click(W_KEY);
	if (kv[0]) {
		glog("panel: the port takes a leading zero");
		fail++;
	}
	kp_open(KP_HTML, 0);
	click(W_KEY);
	if (wcscmp(kv, L"0")) {
		glog("panel: the color refuses a leading zero");
		fail++;
	}
	kp = KP_NONE;
	g_cfg.dur_min = g_cfg.dur_max = 15;
	click(W_MIN_INC);
	if (g_cfg.dur_max != 16) {
		glog("panel: minimum duration 16 leaves the maximum at %d", g_cfg.dur_max);
		fail++;
	}
	click(W_MAX_DEC);
	if (g_cfg.dur_min != 15) {
		glog("panel: maximum duration 15 leaves the minimum at %d", g_cfg.dur_min);
		fail++;
	}
	active = hover = W_QUIT;
	ok = st(W_QUIT) == 2;
	hover = W_NONE;
	ok = ok && !st(W_QUIT);
	active = W_SIZE;
	ok = ok && st(W_SIZE) == 2;
	active = W_NONE;
	if (!ok) {
		glog("panel: a pressed button or slider has the wrong look");
		fail++;
	}
	g_cfg = saved;
	return fail;
}
#endif
