#include <math.h>
#include <stdbool.h>
#include <wchar.h>
#include <windows.h>

#include "cfg.h"
#include "lang.h"
#include "main.h"

enum { PL_ONE, PL_FR, PL_EAST, PL_POLISH, PL_NONE };

struct lang_info {
	const WCHAR *name, *locale, *date[3];
	int plural;
	const WCHAR *const *s, *pre;
};

static const WCHAR *const t_en[S_COUNT] = {
	[S_APP_NAME] = L"Ghostlay",
	[S_CONFIGURATION] = L"Configuration",
	[S_RESET] = L"Reset",
	[S_DEFAULT] = L"Default",
	[S_BEHAVIOR] = L"Behavior",
	[S_VOLUME] = L"Volume",
	[S_HEADSET] = L"Headset",
	[S_W_SIDE_L] = L"L",
	[S_W_SIDE_R] = L"R",
	[S_W_HISTORY] = L"History",
	[S_W_RECENT] = L"Recent notifications",
	[S_W_HIST_EMPTY] = L"No recent notifications",
	[S_W_HIST_KEPT] = L"The last 20 are kept here",
	[S_W_CLEAR] = L"Clear all",
	[S_W_DND] = L"Do not disturb",
	[S_W_MISSED_ONE] = L"%d missed",
	[S_W_MISSED_FEW] = L"%d missed",
	[S_W_MISSED_MANY] = L"%d missed",
	[S_W_HANDED] = L"Held in hand",
	[S_W_FOOT] = L"Foot",
	[S_W_SHOULDER] = L"Shoulder",
	[S_W_ELBOW] = L"Elbow",
	[S_W_KNEE] = L"Knee",
	[S_W_WRIST] = L"Wrist",
	[S_W_ANKLE] = L"Ankle",
	[S_W_WAIST] = L"Waist",
	[S_W_CHEST] = L"Chest",
	[S_W_CAMERA] = L"Camera",
	[S_W_KEYBOARD] = L"Keyboard",
	[S_N_LOW_BATTERY] = L"Low battery",
	[S_N_CHARGING] = L"Plugged in",
	[S_N_NOT_CHARGING] = L"Unplugged",
	[S_N_DEV_CONTROLLER] = L"Controller",
	[S_N_DEV_TRACKER] = L"Tracker %d",
	[S_N_TEST_TITLE] = L"Test notification",
	[S_N_TEST_BODY] = L"This is where your notifications will appear",
	[S_N_MESSAGES_ONE] = L"%d message",
	[S_N_MESSAGES_FEW] = L"%d messages",
	[S_N_MESSAGES_MANY] = L"%d messages",
	[S_P_GENERAL] = L"General",
	[S_P_WATCH] = L"Watch",
	[S_P_CARDS] = L"Cards",
	[S_P_NOTIFICATIONS] = L"Notifications",
	[S_P_ALERTS] = L"Alerts",
	[S_P_GRAB_HINT] = L"Hold the bar to move",
	[S_G_PREFERENCES] = L"Preferences",
	[S_G_LANGUAGE] = L"Language",
	[S_G_LANGUAGE_SUB] = L"Used for all Ghostlay text",
	[S_G_AUTOLAUNCH] = L"Launch with SteamVR",
	[S_G_AUTOLAUNCH_SUB] = L"Ghostlay starts and stops with SteamVR",
	[S_G_ABOUT] = L"About",
	[S_G_VERSION] = L"Version",
	[S_G_QUIT_SECTION] = L"Quit",
	[S_G_QUIT_SUB] = L"Ends Ghostlay for this SteamVR session",
	[S_G_QUIT] = L"Quit Ghostlay",
	[S_WP_PLACEMENT] = L"Placement",
	[S_WP_WRIST] = L"Wrist",
	[S_WP_WRIST_SUB] = L"Hand that wears the watch",
	[S_WP_LEFT] = L"Left",
	[S_WP_RIGHT] = L"Right",
	[S_WP_SIZE] = L"Watch size",
	[S_WP_SIZE_SUB] = L"Default: 12.7 cm wide",
	[S_WP_ANGLE] = L"Viewing angle",
	[S_WP_ANGLE_SUB] = L"How far it can tilt before it hides",
	[S_WP_OPACITY] = L"Opacity",
	[S_WP_OPACITY_SUB] = L"Lower it to see through the watch",
	[S_WP_DISPLAY] = L"Display",
	[S_WP_TIME_FORMAT] = L"Time format",
	[S_WP_PREVIEW] = L"Preview: %ls",
	[S_WP_ACCENT] = L"Accent color",
	[S_WP_ACCENT_SUB] = L"Time separator, buttons, highlights",
	[S_WP_CHOOSE] = L"Choose…",
	[S_WP_MEDIA] = L"Media controls",
	[S_WP_MEDIA_SUB] = L"Shows the current track and its controls",
	[S_C_WHEEL] = L"Color wheel",
	[S_C_BRIGHTNESS] = L"Brightness",
	[S_C_SELECTED] = L"Selected color",
	[S_C_READABLE] = L"Readable",
	[S_C_LOW_CONTRAST] = L"Low contrast",
	[S_C_HTML] = L"HTML code",
	[S_C_PRESETS] = L"Presets",
	[S_C_RESET] = L"Default color",
	[S_CP_SHARED] = L"These settings apply to notifications and alerts.",
	[S_CP_PREVIEW] = L"Preview",
	[S_CP_POSITION] = L"Position",
	[S_CP_DISTANCE] = L"Distance",
	[S_CP_HEIGHT] = L"Angle below gaze",
	[S_CP_HOFF] = L"Horizontal offset",
	[S_CP_SIZE] = L"Size",
	[S_CP_DURATION] = L"Display duration",
	[S_CP_MIN] = L"Minimum",
	[S_CP_MAX] = L"Maximum",
	[S_NP_SHOW] = L"Show notifications",
	[S_NP_SHOW_SUB] = L"When off, nothing is shown or saved. Alerts are not affected.",
	[S_NP_SEND_TEST] = L"Test notification",
	[S_NP_NOTIF_SOUND] = L"Notification sound",
	[S_NP_DISCORD] = L"Discord",
	[S_NP_DISCORD_SUB] = L"Read from Windows notifications",
	[S_NP_DISCORD_SHOW] = L"Show Discord notifications",
	[S_NP_DISCORD_ACTIVE] = L"Active",
	[S_NP_DISCORD_BLOCKED] = L"Blocked by Windows privacy settings",
	[S_NP_DISCORD_UNAVAILABLE] = L"Unavailable: the notification database cannot be read",
	[S_NP_EXTERNAL] = L"External notifications",
	[S_NP_RECEIVE] = L"Receive notifications from other apps",
	[S_NP_RECEIVE_SUB] = L"XSOverlay-compatible apps such as VRCX or OyasumiVR",
	[S_NP_PORT] = L"UDP port",
	[S_NP_PORT_SUB] = L"Local port for incoming notifications",
	[S_NP_LISTENING] = L"Listening on",
	[S_NP_PORT_IN_USE] = L"Port in use by %ls",
	[S_NP_UDP_OFF] = L"Off",
	[S_NP_UDP_ERROR] = L"Port unavailable",
	[S_NP_STARTING] = L"Starting…",
	[S_AP_TEST] = L"Test alert",
	[S_AP_TYPES] = L"Alert types",
	[S_AP_ALERTS_SUB] = L"Notifies when a battery reaches a threshold",
	[S_AP_CHARGE] = L"Charging",
	[S_AP_CHARGE_SUB] = L"Notifies when a device is plugged in or unplugged",
	[S_AP_SOUND] = L"Alert sound",
	[S_AP_SOUND_SUB] = L"Plays a sound with each alert",
	[S_AP_DND] = L"Show during Do not disturb",
	[S_AP_DND_SUB] = L"Alerts still appear while Do not disturb is on",
	[S_AP_THRESHOLDS] = L"Thresholds",
	[S_AP_ADD] = L"Add threshold",
	[S_AP_WARNING] = L"Warning",
	[S_AP_BELOW] = L"below a threshold",
	[S_AP_CRITICAL] = L"Critical",
	[S_AP_LOWEST] = L"lowest threshold",
	[S_AP_DEVICES] = L"Monitored devices",
	[S_AP_CONTROLLERS] = L"Controllers",
	[S_AP_TRACKERS] = L"Trackers",
	[S_KP_THRESHOLD] = L"Threshold",
	[S_KP_PORT_HINT] = L"Between 1024 and 65535",
	[S_KP_HEX_HINT] = L"6 hex digits",
	[S_KP_TAKEN] = L"This threshold already exists",
	[S_KP_CLEAR] = L"Clear",
	[S_KP_OK] = L"OK",
};

static const WCHAR *const t_fr[S_COUNT] = {
	[S_APP_NAME] = L"Ghostlay",
	[S_CONFIGURATION] = L"Configuration",
	[S_RESET] = L"Réinitialiser",
	[S_DEFAULT] = L"Par défaut",
	[S_BEHAVIOR] = L"Comportement",
	[S_VOLUME] = L"Volume",
	[S_HEADSET] = L"Casque",
	[S_W_SIDE_L] = L"G",
	[S_W_SIDE_R] = L"D",
	[S_W_HISTORY] = L"Historique",
	[S_W_RECENT] = L"Notifications récentes",
	[S_W_HIST_EMPTY] = L"Aucune notification récente",
	[S_W_HIST_KEPT] = L"Les 20 dernières sont gardées ici",
	[S_W_CLEAR] = L"Tout effacer",
	[S_W_DND] = L"Ne pas déranger",
	[S_W_MISSED_ONE] = L"%d manquée",
	[S_W_MISSED_FEW] = L"%d manquées",
	[S_W_MISSED_MANY] = L"%d manquées",
	[S_W_HANDED] = L"En main",
	[S_W_FOOT] = L"Pied",
	[S_W_SHOULDER] = L"Épaule",
	[S_W_ELBOW] = L"Coude",
	[S_W_KNEE] = L"Genou",
	[S_W_WRIST] = L"Poignet",
	[S_W_ANKLE] = L"Cheville",
	[S_W_WAIST] = L"Taille",
	[S_W_CHEST] = L"Poitrine",
	[S_W_CAMERA] = L"Caméra",
	[S_W_KEYBOARD] = L"Clavier",
	[S_N_LOW_BATTERY] = L"Batterie faible",
	[S_N_CHARGING] = L"Branché",
	[S_N_NOT_CHARGING] = L"Débranché",
	[S_N_DEV_CONTROLLER] = L"Manette",
	[S_N_DEV_TRACKER] = L"Tracker %d",
	[S_N_TEST_TITLE] = L"Notification de test",
	[S_N_TEST_BODY] = L"C’est ici que s’afficheront vos notifications",
	[S_N_MESSAGES_ONE] = L"%d message",
	[S_N_MESSAGES_FEW] = L"%d messages",
	[S_N_MESSAGES_MANY] = L"%d messages",
	[S_P_GENERAL] = L"Général",
	[S_P_WATCH] = L"Montre",
	[S_P_CARDS] = L"Cartes",
	[S_P_NOTIFICATIONS] = L"Notifications",
	[S_P_ALERTS] = L"Alertes",
	[S_P_GRAB_HINT] = L"Maintenez la barre pour déplacer",
	[S_G_PREFERENCES] = L"Préférences",
	[S_G_LANGUAGE] = L"Langue",
	[S_G_LANGUAGE_SUB] = L"Utilisée pour tous les textes de Ghostlay",
	[S_G_AUTOLAUNCH] = L"Lancer avec SteamVR",
	[S_G_AUTOLAUNCH_SUB] = L"Ghostlay démarre et s’arrête avec SteamVR",
	[S_G_ABOUT] = L"À propos",
	[S_G_VERSION] = L"Version",
	[S_G_QUIT_SECTION] = L"Quitter",
	[S_G_QUIT_SUB] = L"Ferme Ghostlay pour cette session SteamVR",
	[S_G_QUIT] = L"Quitter Ghostlay",
	[S_WP_PLACEMENT] = L"Emplacement",
	[S_WP_WRIST] = L"Poignet",
	[S_WP_WRIST_SUB] = L"Main qui porte la montre",
	[S_WP_LEFT] = L"Gauche",
	[S_WP_RIGHT] = L"Droite",
	[S_WP_SIZE] = L"Taille de la montre",
	[S_WP_SIZE_SUB] = L"Par défaut : 12,7 cm de large",
	[S_WP_ANGLE] = L"Angle d’apparition",
	[S_WP_ANGLE_SUB] = L"Inclinaison tolérée avant de disparaître",
	[S_WP_OPACITY] = L"Opacité",
	[S_WP_OPACITY_SUB] = L"Baissez-la pour voir à travers la montre",
	[S_WP_DISPLAY] = L"Affichage",
	[S_WP_TIME_FORMAT] = L"Format de l’heure",
	[S_WP_PREVIEW] = L"Aperçu : %ls",
	[S_WP_ACCENT] = L"Couleur d’accent",
	[S_WP_ACCENT_SUB] = L"Séparateur de l’heure, boutons, mises en évidence",
	[S_WP_CHOOSE] = L"Choisir…",
	[S_WP_MEDIA] = L"Contrôles média",
	[S_WP_MEDIA_SUB] = L"Affiche le morceau en cours et ses contrôles",
	[S_C_WHEEL] = L"Roue chromatique",
	[S_C_BRIGHTNESS] = L"Luminosité",
	[S_C_SELECTED] = L"Couleur choisie",
	[S_C_READABLE] = L"Lisible",
	[S_C_LOW_CONTRAST] = L"Contraste faible",
	[S_C_HTML] = L"Code HTML",
	[S_C_PRESETS] = L"Préréglages",
	[S_C_RESET] = L"Couleur par défaut",
	[S_CP_SHARED] = L"Ces réglages s’appliquent aux notifications et aux alertes.",
	[S_CP_PREVIEW] = L"Aperçu",
	[S_CP_POSITION] = L"Position",
	[S_CP_DISTANCE] = L"Distance",
	[S_CP_HEIGHT] = L"Angle sous le regard",
	[S_CP_HOFF] = L"Décalage horizontal",
	[S_CP_SIZE] = L"Taille",
	[S_CP_DURATION] = L"Durée d’affichage",
	[S_CP_MIN] = L"Minimum",
	[S_CP_MAX] = L"Maximum",
	[S_NP_SHOW] = L"Afficher les notifications",
	[S_NP_SHOW_SUB] = L"Désactivé, rien n’est affiché ni enregistré. Les alertes ne sont pas concernées.",
	[S_NP_SEND_TEST] = L"Tester une notification",
	[S_NP_NOTIF_SOUND] = L"Son de notification",
	[S_NP_DISCORD] = L"Discord",
	[S_NP_DISCORD_SUB] = L"Lues dans les notifications de Windows",
	[S_NP_DISCORD_SHOW] = L"Afficher les notifications Discord",
	[S_NP_DISCORD_ACTIVE] = L"Actif",
	[S_NP_DISCORD_BLOCKED] = L"Bloqué par les paramètres de confidentialité de Windows",
	[S_NP_DISCORD_UNAVAILABLE] = L"Indisponible : la base des notifications est illisible",
	[S_NP_EXTERNAL] = L"Notifications externes",
	[S_NP_RECEIVE] = L"Recevoir les notifications d’autres applis",
	[S_NP_RECEIVE_SUB] = L"Applis compatibles XSOverlay comme VRCX ou OyasumiVR",
	[S_NP_PORT] = L"Port UDP",
	[S_NP_PORT_SUB] = L"Port local des notifications entrantes",
	[S_NP_LISTENING] = L"À l’écoute sur",
	[S_NP_PORT_IN_USE] = L"Port utilisé par %ls",
	[S_NP_UDP_OFF] = L"Désactivé",
	[S_NP_UDP_ERROR] = L"Port indisponible",
	[S_NP_STARTING] = L"Démarrage…",
	[S_AP_TEST] = L"Tester une alerte",
	[S_AP_TYPES] = L"Types d’alerte",
	[S_AP_ALERTS_SUB] = L"Prévient quand une batterie atteint un seuil",
	[S_AP_CHARGE] = L"Charge",
	[S_AP_CHARGE_SUB] = L"Prévient quand un appareil est branché ou débranché",
	[S_AP_SOUND] = L"Son d’alerte",
	[S_AP_SOUND_SUB] = L"Joue un son à chaque alerte",
	[S_AP_DND] = L"Afficher en mode Ne pas déranger",
	[S_AP_DND_SUB] = L"Les alertes s’affichent même quand Ne pas déranger est actif",
	[S_AP_THRESHOLDS] = L"Seuils",
	[S_AP_ADD] = L"Ajouter un seuil",
	[S_AP_WARNING] = L"Avertissement",
	[S_AP_BELOW] = L"sous un seuil",
	[S_AP_CRITICAL] = L"Critique",
	[S_AP_LOWEST] = L"seuil le plus bas",
	[S_AP_DEVICES] = L"Appareils surveillés",
	[S_AP_CONTROLLERS] = L"Manettes",
	[S_AP_TRACKERS] = L"Trackers",
	[S_KP_THRESHOLD] = L"Seuil",
	[S_KP_PORT_HINT] = L"Entre 1024 et 65535",
	[S_KP_HEX_HINT] = L"6 chiffres hexadécimaux",
	[S_KP_TAKEN] = L"Ce seuil existe déjà",
	[S_KP_CLEAR] = L"Effacer",
	[S_KP_OK] = L"OK",
};

static const struct lang_info info[LANG_COUNT] = {
	[LANG_EN] = { L"English", L"en-US", { L"dddd d MMM", L"ddd d MMM", L"d MMM" }, PL_ONE, t_en, NULL },
	[LANG_FR] = { L"Français", L"fr-FR", { L"dddd d MMM", L"ddd d MMM", L"d MMM" }, PL_FR, t_fr, NULL },
};

static struct {
	int lang, pct;
	WCHAR am[16], pm[16], dec;
} lc = { .lang = -1 };

void lang_ampm(int l, bool pm, WCHAR *b, int n) {
	if (GetLocaleInfoEx(info[l].locale, pm ? LOCALE_S2359 : LOCALE_S1159, b, n) < 2) {
		put(b, n, pm ? L"PM" : L"AM");
	}
}

static void locale_data(void) {
	const WCHAR *loc;
	WCHAR d[8];
	DWORD v = 1;
	if (lc.lang == g_cfg.lang) return;
	lc.lang = g_cfg.lang;
	loc = info[lc.lang].locale;
	lang_ampm(lc.lang, false, lc.am, 16);
	lang_ampm(lc.lang, true, lc.pm, 16);
	lc.dec = GetLocaleInfoEx(loc, LOCALE_SDECIMAL, d, 8) > 1 ? d[0] : L'.';
	lc.pct = GetLocaleInfoEx(loc, LOCALE_IPOSITIVEPERCENT | LOCALE_RETURN_NUMBER, (WCHAR *)&v, sizeof(v) / sizeof(WCHAR)) ? (int)v : 1;
}

const WCHAR *tr(enum str_id id) {
	return info[g_cfg.lang].s[id];
}

static int plural(int rule, int n) {
	int a = n < 0 ? -n : n, t = a % 10, h = a % 100;
	bool few = t >= 2 && t <= 4 && (h < 12 || h > 14);
	switch (rule) {
	case PL_FR:
		return a <= 1 ? 0 : 2;
	case PL_EAST:
		return t == 1 && h != 11 ? 0 : few ? 1 : 2;
	case PL_POLISH:
		return a == 1 ? 0 : few ? 1 : 2;
	case PL_NONE:
		return 0;
	}
	return a == 1 ? 0 : 2;
}

const WCHAR *tr_n(enum str_id one, int n) {
	return tr((enum str_id)(one + plural(info[g_cfg.lang].plural, n)));
}

const WCHAR *lang_native_name(int l) {
	return info[l].name;
}

const WCHAR *lang_locale_of(int l) {
	return info[l].locale;
}

const WCHAR *lang_locale(void) {
	return lang_locale_of(g_cfg.lang);
}

void fmt_time(WCHAR *b, int n, const SYSTEMTIME *t, bool h24) {
	if (h24) {
		swprintf(b, n, L"%02d:%02d", t->wHour, t->wMinute);
	} else {
		swprintf(b, n, L"%d:%02d", t->wHour % 12 ? t->wHour % 12 : 12, t->wMinute);
	}
}

const WCHAR *fmt_ampm(const SYSTEMTIME *t) {
	locale_data();
	return t->wHour < 12 ? lc.am : lc.pm;
}

bool lang_ampm_first(int l) {
	return info[l].pre != NULL;
}

void fmt_time_ampm(WCHAR *b, int n, const SYSTEMTIME *t, bool h24) {
	const WCHAR *pre = info[g_cfg.lang].pre;
	WCHAR tm[16];
	fmt_time(tm, 16, t, h24);
	if (h24) {
		put(b, n, tm);
	} else if (pre) {
		swprintf(b, n, L"%ls%ls%ls", fmt_ampm(t), pre, tm);
	} else {
		swprintf(b, n, L"%ls %ls", tm, fmt_ampm(t));
	}
}

void fmt_date_wd(WCHAR *b, int n, const SYSTEMTIME *t, int wd) {
	const struct lang_info *l = &info[g_cfg.lang];
	if (GetDateFormatEx(l->locale, 0, t, l->date[wd], b, n, NULL) < 2) {
		b[0] = 0;
		return;
	}
	CharUpperBuffW(b, 1);
}

void fmt_num(WCHAR *b, int n, double v, int decimals, const WCHAR *unit) {
	WCHAR num[32], *p;
	locale_data();
	if (fabs(v) < 0.5 * pow(10, -decimals)) {
		v = 0;
	}
	swprintf(num, 32, L"%.*f", decimals, v);
	for (p = num; *p; p++) {
		if (*p == L'.') {
			*p = lc.dec;
		}
	}
	if (!unit || !*unit) {
		put(b, n, num);
	} else if (!wcscmp(unit, L"%")) {
		swprintf(b, n, lc.pct == 0 ? L"%ls\u00a0%%" : lc.pct == 2 ? L"%%%ls" : lc.pct == 3 ? L"%%\u00a0%ls" : L"%ls%%", num);
	} else {
		swprintf(b, n, unit[0] == L'°' ? L"%ls%ls" : L"%ls\u00a0%ls", num, unit);
	}
}

void fmt_hms(WCHAR *b, int n, double secs) {
	long s = secs > 0 ? (long)secs : 0;
	swprintf(b, n, L"%ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
}

void fmt_clock(WCHAR *b, int n, double secs) {
	long s = secs > 0 ? (long)secs : 0;
	if (s >= 3600) {
		fmt_hms(b, n, secs);
	} else {
		swprintf(b, n, L"%ld:%02ld", s / 60, s % 60);
	}
}

#ifdef GL_TESTS
static int check(const WCHAR *got, const WCHAR *want, const char *what) {
	char g[256], w[256];
	if (!wcscmp(got, want)) return 0;
	to_utf8(got, g, sizeof(g));
	to_utf8(want, w, sizeof(w));
	glog("lang: %s gave \"%s\", expected \"%s\"", what, g, w);
	return 1;
}

static int plural_test(void) {
	static const struct { int lang, n; enum str_id want; } c[] = {
		{ LANG_EN, 1, S_N_MESSAGES_ONE }, { LANG_EN, 0, S_N_MESSAGES_MANY }, { LANG_EN, 2, S_N_MESSAGES_MANY }, { LANG_FR, 0, S_N_MESSAGES_ONE }, { LANG_FR, 1, S_N_MESSAGES_ONE }, { LANG_FR, 2, S_N_MESSAGES_MANY },
	};
	int fail = 0, i;
	for (i = 0; i < (int)ARRAYSIZE(c); i++) {
		g_cfg.lang = c[i].lang;
		if (tr_n(S_N_MESSAGES_ONE, c[i].n) != tr(c[i].want)) {
			glog("lang: wrong plural for %d in %ls", c[i].n, lang_locale_of(c[i].lang));
			fail++;
		}
	}
	return fail;
}

int lang_selftest(void) {
	int saved = g_cfg.lang, fail = plural_test(), i;
	WCHAR b[128];
	SYSTEMTIME t = { .wYear = 2026, .wMonth = 10, .wDayOfWeek = 5, .wDay = 23, .wHour = 21, .wMinute = 47, .wSecond = 7 };
	for (i = 0; i < S_COUNT; i++) {
		if (!t_en[i] || !t_fr[i]) {
			glog("lang: string %d missing (%s)", i, t_en[i] ? "fr" : "en");
			fail++;
		}
	}
	g_cfg.lang = LANG_EN;
	fmt_date_wd(b, 128, &t, 0);
	fail += check(b, L"Friday 23 Oct", "en date");
	fmt_date_wd(b, 128, &t, 1);
	fail += check(b, L"Fri 23 Oct", "en short weekday date");
	fmt_date_wd(b, 128, &t, 2);
	fail += check(b, L"23 Oct", "en date without weekday");
	fmt_time(b, 128, &t, false);
	fail += check(b, L"9:47", "en 12 h time");
	fail += check(fmt_ampm(&t), L"PM", "en am/pm");
	fmt_time_ampm(b, 128, &t, false);
	fail += check(b, L"9:47 PM", "en 12 h time with am/pm");
	fmt_num(b, 128, 78, 0, L"%");
	fail += check(b, L"78%", "en percent");
	fmt_num(b, 128, 0.55, 2, L"m");
	fail += check(b, L"0.55\u00a0m", "en metres");
	fmt_num(b, 128, -0.001, 0, L"cm");
	fail += check(b, L"0\u00a0cm", "en zero");
	fmt_num(b, 128, 13, 0, L"°");
	fail += check(b, L"13°", "en degrees");
	fmt_hms(b, 128, 4987.5);
	fail += check(b, L"1:23:07", "uptime");
	fmt_clock(b, 128, 161);
	fail += check(b, L"2:41", "media clock");
	g_cfg.lang = LANG_FR;
	fmt_date_wd(b, 128, &t, 2);
	fail += check(b, L"23 oct.", "fr date without weekday");
	fmt_time(b, 128, &t, true);
	fail += check(b, L"21:47", "fr 24 h time");
	fmt_num(b, 128, 78, 0, L"%");
	fail += check(b, L"78\u00a0%", "fr percent");
	fmt_num(b, 128, 0.55, 2, L"m");
	fail += check(b, L"0,55\u00a0m", "fr metres");
	fail += check(tr(S_WP_LEFT), L"Gauche", "fr watch label");
	g_cfg.lang = saved;
	return fail;
}
#endif
