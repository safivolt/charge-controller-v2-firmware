/*
 * Copyright (c) 2026 Safivolt.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "display_ui.h"
#include "assets/saficharge_fonts.h"
#include "assets/saficharge_icons.h"

#include <math.h>
#include <string.h>

/* snprintk (cbprintf) is already linked; newlib's snprintf would add ~7 KB. */
#include <zephyr/sys/printk.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/logging/log.h>
#include <lvgl.h>
#include <lvgl_zephyr.h>
#include <lvgl_mem.h>

LOG_MODULE_REGISTER(display_ui, LOG_LEVEL_INF);

#define UI_SCREEN_W             480

/*
 * Welcome page layout (480x320). The logo is a 297x209 bitmap drawn at ~80%
 * (LV_SCALE_NONE == 256 == 1x); scaling down keeps it sharp.
 */
#define WELCOME_LOGO_SCALE      205
#define WELCOME_LOGO_Y_OFS      (-12) /* from screen centre */
#define WELCOME_TEXT_Y          254   /* "WELCOME" */
#define WELCOME_BAR_Y           274
#define WELCOME_BAR_W           160
#define WELCOME_BAR_H           4
#define WELCOME_FOOTER_Y        287   /* "Powered by Safivolt" */
#define WELCOME_SERIAL_MARGIN   8     /* serial number inset from the bottom-right corner */

/* Colours besides the brand orange/cream */
#define UI_COLOR_WHITE          0xFFFFFF
#define UI_COLOR_INK            0x1C1C1C /* card outline, badge, readout panel, battery */
#define UI_COLOR_YELLOW         0xFFC93C /* readout digits, bolt */
#define UI_COLOR_TEXT           0x4A4540 /* card captions, serial number */
#define UI_COLOR_DOT_IDLE       0xD9D3C0
#define UI_COLOR_SN_LABEL       0x8A8478 /* "S/N" prefix on cream */
#define UI_COLOR_FADED          0xFCC7A2 /* 60% white over the brand orange */
#define UI_COLOR_BAR_EMPTY      0xE6E0D2 /* empty battery bar */
#define UI_COLOR_GREEN          0x1FA34A /* success: dots, full battery, banner tick */
#define UI_COLOR_DOT_ACTIVE     UI_COLOR_GREEN /* meter reading received */
#define UI_COLOR_GREEN_TEXT     0x1B7A38 /* banner text, darker for contrast on the tint */
#define UI_COLOR_GREEN_TINT     0xE3F1DF /* banner background */
#define UI_COLOR_RED            0xD93025 /* fault: error banner outline and icon, fault card, X badge */
#define UI_COLOR_RED_TEXT       0xB3261E /* error banner text, "FAULT", darker for contrast */
#define UI_COLOR_RED_TINT       0xFCE4E2 /* error banner background */

/* Status bar (shared by the home and charging pages) */
#define STATUS_H                40

/* Download icon: 14x14 tray (2 px stroke) with an arrow dropping into it */
#define STATUS_DL_SIZE          14
#define STATUS_DL_STROKE        2
#define STATUS_DL_TRAY_SIDE_H   6
#define STATUS_DL_ARROW_Y       (-1) /* arrow label top; glyph ink then spans y 0..9 */

/* Arrow bob: drops this far below rest and back, this long each way */
#define STATUS_BOB_PX           2
#define STATUS_BOB_MS           500

/* "Up to date" chip icon, 14x14: 10x10 body with a 1 px outline, two 2 px pins
 * per side and a small tick inside. Thin and faded so it does not draw attention.
 */
#define STATUS_CHIP_SIZE        14
#define STATUS_CHIP_BODY        10
#define STATUS_CHIP_PIN_LEN     2
#define STATUS_CHIP_PIN_OFS     4   /* pin positions along a side: 4 and 9 (14 - 4 - 1) */

/* White readout card (meter reading, energy this session) */
#define CARD_H                  118
#define CARD_BORDER             3
#define CARD_RADIUS             14
#define CARD_BADGE_D            34  /* bolt badge diameter, centred on the card's top edge */
#define CARD_PANEL_H            44
#define CARD_PANEL_Y            22  /* inside the card's border */
#define CARD_PANEL_PAD_R        10
#define CARD_DOT_COUNT          3
#define CARD_DOT_D              8
#define CARD_DOT_GAP            8

/* "Reading received" chase: the dots turn green one after the other and stay lit;
 * once the third is green they hold briefly, then all fade off together.
 *   dot 0: 0..300 ms, dot 1: 250..550 ms, dot 2: 500..800 ms (grey -> green)
 *   hold until 1000 ms, then all green -> grey by 1400 ms
 */
#define DOT_STAGGER_MS          250 /* start offset between neighbouring dots */
#define DOT_FADE_IN_MS          300 /* one dot grey -> green */
#define DOT_HOLD_MS             200 /* all three green */
#define DOT_FADE_OUT_MS         400 /* all three green -> grey */
#define DOT_FADE_OUT_START_MS   ((CARD_DOT_COUNT - 1) * DOT_STAGGER_MS + DOT_FADE_IN_MS + DOT_HOLD_MS)
#define DOT_CHASE_MS            (DOT_FADE_OUT_START_MS + DOT_FADE_OUT_MS)
#define DOT_GLOW_W              10  /* soft green glow (shadow) around a lit dot */
#define DOT_GLOW_SPREAD         1
#define DOT_GLOW_OPA            LV_OPA_60 /* glow opacity at full green */
#define CARD_DOTS_Y             74  /* inside the card's border */
#define CARD_CAPTION_Y          88  /* inside the card's border */

#define SERIAL_MARGIN           8

/* Home page layout (480x320) */
#define HOME_PRICE_W            340 /* dark pill with the price per kWh */
#define HOME_PRICE_H            84
#define HOME_PRICE_Y            66
#define HOME_NOTE_GAP           18  /* banknote -> price value */
#define HOME_PRICE_UNIT_GAP     14  /* price value -> "KSh / kWh" */
#define HOME_CARD_W             208
#define HOME_CARD_Y             180
#define HOME_PANEL_W            172

/* Home error page: the home page plus a blinking warning icon and a caption, in the
 * free space right of the meter card. The icon is saficharge_icon_warning */
#define HOME_ERR_ICON_X         366
#define HOME_ERR_ICON_Y         188
#define HOME_ERR_MARK_W         10  /* "!": bar width and dot diameter */
#define HOME_ERR_MARK_BAR_Y     24  /* inside the icon */
#define HOME_ERR_MARK_BAR_H     32
#define HOME_ERR_MARK_DOT_Y     60
#define HOME_ERR_TEXT_Y         275
#define HOME_ERR_BLINK_MS       600 /* icon fade, each way */

/* Charging page layout (480x320): battery on the left, two cards on the right */
#define CHG_BATT_X              30
#define CHG_BATT_Y              64
#define CHG_BATT_W              148
#define CHG_BATT_H              244
#define CHG_BATT_BORDER         5
#define CHG_BATT_RADIUS         14
#define CHG_BATT_PAD            8   /* border -> bars */
#define CHG_CAP_W               56  /* terminal on top of the battery */
#define CHG_CAP_H               16  /* 2 px tuck under the body's border */
#define CHG_BAR_COUNT           5
#define CHG_BAR_GAP             7
#define CHG_BAR_RADIUS          5
#define CHG_BLINK_MS            600 /* active bar fade, each way */

#define CHG_RIGHT_X             212
#define CHG_RIGHT_W             238
#define CHG_ENERGY_Y            76
#define CHG_ENERGY_PANEL_W      200
#define CHG_AMOUNT_Y            221
#define CHG_AMOUNT_H            76
#define CHG_AMOUNT_PAD          14
#define CHG_AMOUNT_VALUE_Y      4
#define CHG_AMOUNT_CAPTION_Y    46
#define CHG_AMOUNT_KSH_GAP      8

/* Charge complete page layout (480x320): banner, battery + two cards, thank-you line */
#define CMP_BANNER_X            20
#define CMP_BANNER_Y            48
#define CMP_BANNER_W            440
#define CMP_BANNER_H            38
#define CMP_BANNER_RADIUS       12
#define CMP_BANNER_TICK_D       24  /* green circle with the tick */
#define CMP_BANNER_GAP          10  /* tick circle -> text */
#define CMP_BATT_X              36
#define CMP_BATT_Y              108
#define CMP_BATT_W              104
#define CMP_BATT_H              152
#define CMP_RIGHT_X             168
#define CMP_RIGHT_W             292
#define CMP_ENERGY_Y            108
#define CMP_ENERGY_H            100 /* no dots, so shorter than CARD_H */
#define CMP_ENERGY_PANEL_W      256
#define CMP_TOTAL_Y             216
#define CMP_TOTAL_H             44
#define CMP_TOTAL_PAD           14
#define CMP_TOTAL_GAP           10  /* banknote -> "TOTAL" */
#define CMP_TOTAL_KSH_GAP       6   /* "KSh" -> amount */
#define CMP_THANKS_Y            266
#define CMP_THANKS_GAP          6   /* "Thank you for using" -> wordmark */
#define CMP_RULE_W              44  /* orange rule either side of the thank-you line */
#define CMP_RULE_GAP            12

/* Error page layout (480x320): banner, three device cards, support panel */
#define ERR_X                   16
#define ERR_W                   448
#define ERR_BANNER_Y            50
#define ERR_BANNER_H            40
#define ERR_BANNER_ICON_D       26  /* red circle with the "!" */
#define ERR_BANNER_GAP          10  /* circle -> text */
#define ERR_DEVICE_COUNT        3
#define ERR_CARD_Y              112
#define ERR_CARD_W              142
#define ERR_CARD_H              92
#define ERR_CARD_GAP            ((ERR_W - ERR_DEVICE_COUNT * ERR_CARD_W) / (ERR_DEVICE_COUNT - 1))
#define ERR_CARD_ICON_Y         8   /* inside the card's border */
#define ERR_CARD_NAME_Y         42
#define ERR_CARD_STATE_Y        62
#define ERR_BADGE_D             26  /* tick / X badge on the card's top-right corner */
#define ERR_BADGE_BORDER        2   /* cream ring, separates the badge from the outline */
#define ERR_BADGE_INSET         12  /* badge centre, left of the card's right edge */
#define ERR_BMS_W               34  /* battery icon body */
#define ERR_BMS_H               20
#define ERR_BMS_BORDER          2
#define ERR_BMS_NUB_W           3
#define ERR_BMS_NUB_H           8
#define ERR_BMS_ICON_Y          (ERR_CARD_ICON_Y + 4) /* level with the 26 px glyphs */
#define ERR_SUPPORT_Y           216
#define ERR_SUPPORT_H           64
#define ERR_SUPPORT_PAD         14
#define ERR_SUPPORT_TEXT_Y      8   /* "Please contact" */
#define ERR_SUPPORT_WORD_GAP    5   /* wordmark -> "support", about one space */
#define ERR_PHONE_D             32  /* yellow circle with the phone icon */
#define ERR_PHONE_GAP           10  /* circle -> number; leaves ~20 px from "support" to the circle */

/* Firmware update page layout (480x320): title, CURRENT -> NEW cards, countdown */
#define FWU_TITLE_Y             58  /* top of the icon + title group */
#define FWU_ICON_D              44  /* dark circle with the spinning sync icon */
#define FWU_TITLE_GAP           14  /* circle -> title */
#define FWU_SPIN_MS             1500 /* one full turn of the sync icon */
#define FWU_CARD_Y              122
#define FWU_CARD_W              148
#define FWU_CARD_H              76
#define FWU_CARD_GAP            60  /* between the cards; the arrow sits in the middle */
#define FWU_CARD_RADIUS         12
#define FWU_CARD_CAPTION_Y      10  /* inside the card's border */
#define FWU_CARD_VERSION_Y      30
#define FWU_COUNT_Y             212 /* "Restarting in N s" */
#define FWU_BAR_Y               240
#define FWU_BAR_W               314
#define FWU_BAR_H               6
#define FWU_NOTE_Y              256 /* "Please do not switch off ..." */

/* Label bottom -> baseline: price 52 px 14, value 30 px 8, text 20 px 6, Montserrat 14 3.
 * Used to sit a smaller label on the baseline of the number next to it.
 */
#define PRICE_UNIT_BASELINE_FIX (-(14 - 6))
#define VALUE_UNIT_BASELINE_FIX (-(8 - 3))
#define VALUE_KSH_BASELINE_FIX  (-(8 - 6))

/* Firmware update indicator states */
enum status_update_state {
	STATUS_UPDATE_UNKNOWN = 0, /* not drawn yet */
	STATUS_UPDATE_NONE,        /* up to date */
	STATUS_UPDATE_DOWNLOADING, /* download in progress, percentage shown */
	STATUS_UPDATE_READY,       /* downloaded, ready to install */
};

/* Live widgets of the status bar; NULL while a page without one is shown. */
static struct {
	lv_obj_t *signal_bars[4];
	lv_obj_t *link;
	lv_obj_t *version;
	lv_obj_t *chip_icon;   /* chip + tick: up to date */
	lv_obj_t *update_icon; /* symbol label: ready to install */
	lv_obj_t *dl_icon;     /* tray + arrow: downloading */
	lv_obj_t *dl_arrow;    /* the arrow, bobbed by an animation */
	lv_obj_t *update_text;
	enum status_update_state update_state;
	uint8_t update_percent;
} status;

/* Live widgets of the home and home error pages; NULL while another page is shown. */
static struct {
	lv_obj_t *value;
	lv_obj_t *unit;
	lv_obj_t *price_value;
	lv_obj_t *price_unit;
} home;

/* "Reading received" dots on the readout card of the home or charging page;
 * NULL while a page without them is shown.
 */
static struct {
	lv_obj_t *dots[CARD_DOT_COUNT];
	bool chase_pending; /* a reading arrived during the chase: play again after it */
} meter_dots;

/* Live widgets of the charging page; NULL while another page is shown. */
static struct {
	lv_obj_t *bars[CHG_BAR_COUNT]; /* [0] is the bottom bar */
	lv_obj_t *energy_value;
	lv_obj_t *energy_unit;
	lv_obj_t *amount_ksh;
	lv_obj_t *amount_value;
	lv_obj_t *amount_caption;
	uint8_t level; /* 0 = not drawn yet */
	bool full;
} charging;

/* Live widgets of the charge complete page; NULL while another page is shown. */
static struct {
	lv_obj_t *bars[CHG_BAR_COUNT]; /* [0] is the bottom bar */
	lv_obj_t *energy_value;
	lv_obj_t *energy_unit;
	lv_obj_t *total_ksh;
	lv_obj_t *total_value;
	uint8_t level; /* filled bars; 0xFF = not drawn yet */
} complete;

/* Device state shown on an error page card */
enum error_device_state {
	ERROR_DEVICE_UNKNOWN = 0, /* not drawn yet */
	ERROR_DEVICE_OK,
	ERROR_DEVICE_FAULT,
};

/* Live widgets of the error page, one per device card (charge controller, energy
 * meter, BMS); NULL while another page is shown.
 */
static struct {
	lv_obj_t *cards[ERR_DEVICE_COUNT];
	lv_obj_t *badges[ERR_DEVICE_COUNT];
	lv_obj_t *badge_icons[ERR_DEVICE_COUNT];
	lv_obj_t *states[ERR_DEVICE_COUNT]; /* "OK" / "FAULT" */
	enum error_device_state state[ERR_DEVICE_COUNT];
} error_page;

/* Live widgets of the firmware update page; NULL while another page is shown. */
static struct {
	lv_obj_t *countdown; /* "Restarting in N s" */
	lv_obj_t *bar_fill;
	int32_t fill_w;      /* -1 = not drawn yet */
} fw_update;

/* Forget every page's widgets; begin_page() then deletes them. */
static void reset_page_state(void)
{
	memset(&status, 0, sizeof(status));
	memset(&home, 0, sizeof(home));
	memset(&meter_dots, 0, sizeof(meter_dots));
	memset(&charging, 0, sizeof(charging));
	memset(&complete, 0, sizeof(complete));
	memset(&error_page, 0, sizeof(error_page));
	memset(&fw_update, 0, sizeof(fw_update));
}

/*
 * Start a new page: forget the previous page's widgets, delete them (and their
 * animations) and repaint the one screen in @p bg_color. Pages are built on the
 * same screen rather than on a fresh one, so the old page is freed *before* the
 * new one is allocated and the LVGL heap only ever holds one page.
 * Call with the LVGL lock held.
 */
static lv_obj_t *begin_page(uint32_t bg_color)
{
	lv_obj_t *screen = lv_screen_active();

	reset_page_state();
	lv_obj_clean(screen);

	lv_obj_set_style_bg_color(screen, lv_color_hex(bg_color), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

	return screen;
}

/* Log how much of the LVGL heap a page needs; the peak shows the headroom left. */
static void end_page(const char *name)
{
#ifdef CONFIG_SYS_HEAP_RUNTIME_STATS
	struct sys_memory_stats stats;

	lvgl_heap_stats(&stats);
	LOG_INF("%s page: LVGL heap %u B used, peak %u B, %u B free",
		name, (unsigned int)stats.allocated_bytes, (unsigned int)stats.max_allocated_bytes,
		(unsigned int)stats.free_bytes);
#else
	ARG_UNUSED(name);
#endif
}

/* Filled, borderless, non-interactive rectangle: the building block for bars,
 * panels, dots and badges. Use LV_OPA_TRANSP for an invisible container.
 */
static lv_obj_t *create_box(lv_obj_t *parent, uint32_t color, lv_opa_t opa, int32_t radius)
{
	lv_obj_t *box = lv_obj_create(parent);

	lv_obj_set_style_bg_color(box, lv_color_hex(color), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(box, opa, LV_PART_MAIN);
	lv_obj_set_style_radius(box, radius, LV_PART_MAIN);
	lv_obj_set_style_border_width(box, 0, LV_PART_MAIN);
	lv_obj_set_style_pad_all(box, 0, LV_PART_MAIN);
	lv_obj_remove_flag(box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));

	return box;
}

/* Transparent box with a coloured outline. */
static lv_obj_t *create_outline(lv_obj_t *parent, uint32_t color, int32_t width, int32_t radius)
{
	lv_obj_t *box = create_box(parent, 0, LV_OPA_TRANSP, radius);

	lv_obj_set_style_border_color(box, lv_color_hex(color), LV_PART_MAIN);
	lv_obj_set_style_border_width(box, width, LV_PART_MAIN);

	return box;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text, uint32_t color,
			      const lv_font_t *font)
{
	lv_obj_t *label = lv_label_create(parent);

	lv_label_set_text(label, text);
	lv_obj_set_style_text_color(label, lv_color_hex(color), LV_PART_MAIN);
	if (font != NULL) {
		lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
	}

	return label;
}

/* Set a label's text only if it changed (avoids needless redraws). Returns true if changed. */
static bool label_update(lv_obj_t *label, const char *text)
{
	if (strcmp(lv_label_get_text(label), text) == 0) {
		return false;
	}
	lv_label_set_text(label, text);
	return true;
}

static void progress_width_anim_cb(void *var, int32_t value)
{
	lv_obj_set_width(static_cast<lv_obj_t *>(var), value);
}

int display_ui_init(void)
{
	const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

	if (!device_is_ready(display)) {
		LOG_ERR("Display %s not ready", display->name);
		return -ENODEV;
	}

	/* Paint the boot screen in the brand colour so the panel never flashes white. */
	lvgl_lock();
	lv_obj_t *screen = lv_screen_active();
	lv_obj_set_style_bg_color(screen, lv_color_hex(SAFICHARGE_COLOR_PRIMARY), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
	lvgl_unlock();

	display_blanking_off(display);

	LOG_INF("Display UI started on %s", display->name);
	return 0;
}

void display_ui_show_welcome_page(uint32_t duration_ms, const char *serial)
{
	lvgl_lock();

	const lv_color_t cream = lv_color_hex(SAFICHARGE_COLOR_SECONDARY);
	lv_obj_t *screen = begin_page(SAFICHARGE_COLOR_PRIMARY);

	/* Logo (icon + "Saficharge" wordmark). A8 image in flash: alpha from the
	 * mask, colour from image_recolor.
	 */
	lv_obj_t *logo = lv_image_create(screen);
	lv_image_set_src(logo, &saficharge_logo);
	lv_obj_set_style_image_recolor(logo, cream, LV_PART_MAIN);
	lv_obj_set_style_image_recolor_opa(logo, LV_OPA_COVER, LV_PART_MAIN);
	lv_image_set_scale(logo, WELCOME_LOGO_SCALE);
	lv_obj_align(logo, LV_ALIGN_CENTER, 0, WELCOME_LOGO_Y_OFS);

	/* "WELCOME" caption */
	lv_obj_t *welcome = lv_label_create(screen);
	lv_label_set_text(welcome, "WELCOME");
	lv_obj_set_style_text_color(welcome, cream, LV_PART_MAIN);
	lv_obj_set_style_text_opa(welcome, LV_OPA_80, LV_PART_MAIN);
	lv_obj_set_style_text_letter_space(welcome, 3, LV_PART_MAIN);
	lv_obj_align(welcome, LV_ALIGN_TOP_MID, 0, WELCOME_TEXT_Y);

	/* Progress bar: translucent track with a fill that grows over duration_ms. */
	lv_obj_t *track = create_box(screen, SAFICHARGE_COLOR_SECONDARY, LV_OPA_40, LV_RADIUS_CIRCLE);
	lv_obj_set_size(track, WELCOME_BAR_W, WELCOME_BAR_H);
	lv_obj_align(track, LV_ALIGN_TOP_MID, 0, WELCOME_BAR_Y);

	lv_obj_t *fill = create_box(track, SAFICHARGE_COLOR_SECONDARY, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(fill, 0, WELCOME_BAR_H);
	lv_obj_align(fill, LV_ALIGN_LEFT_MID, 0, 0);

	lv_anim_t anim;
	lv_anim_init(&anim);
	lv_anim_set_var(&anim, fill);
	lv_anim_set_exec_cb(&anim, progress_width_anim_cb);
	lv_anim_set_values(&anim, 0, WELCOME_BAR_W);
	lv_anim_set_duration(&anim, duration_ms);
	lv_anim_set_path_cb(&anim, lv_anim_path_linear);
	lv_anim_start(&anim);

	/* "Powered by Safivolt" with a yellow bolt (label recolour: "#RRGGBB text#") */
	lv_obj_t *footer = lv_label_create(screen);
	lv_label_set_recolor(footer, true);
	lv_label_set_text(footer, "Powered by Safivolt #FFC93C " LV_SYMBOL_CHARGE "#");
	lv_obj_set_style_text_color(footer, cream, LV_PART_MAIN);
	lv_obj_align(footer, LV_ALIGN_TOP_MID, 0, WELCOME_FOOTER_Y);

	/* Serial number, bottom-right corner */
	if (serial != NULL && serial[0] != '\0') {
		char text[48];

		snprintk(text, sizeof(text), "S/N %s", serial);
		lv_obj_t *sn = create_label(screen, text, UI_COLOR_WHITE, NULL);
		lv_obj_set_style_text_letter_space(sn, 1, LV_PART_MAIN);
		lv_obj_align(sn, LV_ALIGN_BOTTOM_RIGHT, -WELCOME_SERIAL_MARGIN, -WELCOME_SERIAL_MARGIN);
	}

	end_page("Welcome");

	lvgl_unlock();
}

/* ------------------------------------------------------------------------- */
/* Status bar                                                                 */
/* ------------------------------------------------------------------------- */

/* Distance from a label's top to its text baseline. */
static int32_t font_baseline(const lv_font_t *font)
{
	return lv_font_get_line_height(font) - font->base_line;
}

/* Bolt standing in for the "S" + "afivolt": the Safivolt wordmark. Content-sized;
 * its baseline is font_baseline(&saficharge_font_icon_22) below its top.
 */
static lv_obj_t *create_wordmark(lv_obj_t *parent, uint32_t bolt_color, uint32_t text_color)
{
	lv_obj_t *mark = create_box(parent, 0, LV_OPA_TRANSP, 0);
	lv_obj_set_size(mark, LV_SIZE_CONTENT, LV_SIZE_CONTENT);

	lv_obj_t *bolt = create_label(mark, LV_SYMBOL_CHARGE, bolt_color, &saficharge_font_icon_22);
	lv_obj_t *name = create_label(mark, "afivolt", text_color, &saficharge_font_text_20);

	/* Baselines: icon 22 px sits 3 px above its label bottom, text 20 px 6 px. */
	lv_obj_align_to(name, bolt, LV_ALIGN_OUT_RIGHT_BOTTOM, 1, 6 - 3);

	return mark;
}

/* Download icon: an open tray drawn with boxes, and an arrow glyph that can move
 * on its own. Hidden until a download is in progress.
 */
static void status_create_download_icon(lv_obj_t *bar)
{
	lv_obj_t *icon = create_box(bar, 0, LV_OPA_TRANSP, 0);
	lv_obj_set_size(icon, STATUS_DL_SIZE, STATUS_DL_SIZE);
	lv_obj_add_flag(icon, (lv_obj_flag_t)(LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_OVERFLOW_VISIBLE));

	lv_obj_t *left = create_box(icon, UI_COLOR_WHITE, LV_OPA_COVER, 1);
	lv_obj_set_size(left, STATUS_DL_STROKE, STATUS_DL_TRAY_SIDE_H);
	lv_obj_align(left, LV_ALIGN_BOTTOM_LEFT, 0, 0);

	lv_obj_t *right = create_box(icon, UI_COLOR_WHITE, LV_OPA_COVER, 1);
	lv_obj_set_size(right, STATUS_DL_STROKE, STATUS_DL_TRAY_SIDE_H);
	lv_obj_align(right, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

	lv_obj_t *base = create_box(icon, UI_COLOR_WHITE, LV_OPA_COVER, 1);
	lv_obj_set_size(base, STATUS_DL_SIZE, STATUS_DL_STROKE);
	lv_obj_align(base, LV_ALIGN_BOTTOM_MID, 0, 0);

	status.dl_arrow = create_label(icon, SAFICHARGE_SYMBOL_ARROW_DOWN, UI_COLOR_WHITE,
				       &saficharge_font_arrow_10);
	lv_obj_align(status.dl_arrow, LV_ALIGN_TOP_MID, 0, STATUS_DL_ARROW_Y);

	status.dl_icon = icon;
}

/* "Up to date" icon: a chip outline with pins and a tick, all thin and faded.
 * Deliberately unlike the tray icons so it cannot be mistaken for an update state.
 */
static void status_create_chip_icon(lv_obj_t *bar)
{
	lv_obj_t *icon = create_box(bar, 0, LV_OPA_TRANSP, 0);
	lv_obj_set_size(icon, STATUS_CHIP_SIZE, STATUS_CHIP_SIZE);
	lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);

	lv_obj_t *body = create_outline(icon, UI_COLOR_FADED, 1, 2);
	lv_obj_set_size(body, STATUS_CHIP_BODY, STATUS_CHIP_BODY);
	lv_obj_center(body);

	/* Two pins on each side, symmetric about the centre */
	const int32_t near = STATUS_CHIP_PIN_OFS;
	const int32_t far = STATUS_CHIP_SIZE - STATUS_CHIP_PIN_OFS - 1;
	const int32_t edge = STATUS_CHIP_SIZE - STATUS_CHIP_PIN_LEN;

	for (int i = 0; i < 2; i++) {
		const int32_t along = (i == 0) ? near : far;
		const struct {
			int32_t x, y, w, h;
		} pins[4] = {
			{along, 0, 1, STATUS_CHIP_PIN_LEN},    /* top */
			{along, edge, 1, STATUS_CHIP_PIN_LEN}, /* bottom */
			{0, along, STATUS_CHIP_PIN_LEN, 1},    /* left */
			{edge, along, STATUS_CHIP_PIN_LEN, 1}, /* right */
		};

		for (int p = 0; p < 4; p++) {
			lv_obj_t *pin = create_box(icon, UI_COLOR_FADED, LV_OPA_COVER, 0);
			lv_obj_set_pos(pin, pins[p].x, pins[p].y);
			lv_obj_set_size(pin, pins[p].w, pins[p].h);
		}
	}

	lv_obj_t *tick = create_label(body, SAFICHARGE_SYMBOL_TICK, UI_COLOR_FADED,
				      &saficharge_font_tick_7);
	lv_obj_center(tick);

	status.chip_icon = icon;
}

/* Orange status bar: signal bars + link state, wordmark, update state, firmware version. */
static void status_create(lv_obj_t *screen, const display_ui_home_info_t *info)
{
	lv_obj_t *bar = create_box(screen, SAFICHARGE_COLOR_PRIMARY, LV_OPA_COVER, 0);
	lv_obj_set_size(bar, LV_PCT(100), STATUS_H);
	lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 0);

	/* Four rising signal bars, bottoms aligned 12 px above the bar's bottom edge */
	for (int i = 0; i < 4; i++) {
		lv_obj_t *sig = create_box(bar, UI_COLOR_WHITE, LV_OPA_COVER, 1);
		lv_obj_set_size(sig, 4, 6 + 4 * i);
		lv_obj_align(sig, LV_ALIGN_BOTTOM_LEFT, 12 + 6 * i, -12);
		status.signal_bars[i] = sig;
	}

	status.link = create_label(bar, "", UI_COLOR_WHITE, NULL);
	lv_obj_align(status.link, LV_ALIGN_LEFT_MID, 42, 0);

	lv_obj_center(create_wordmark(bar, UI_COLOR_YELLOW, UI_COLOR_WHITE));

	status.version = create_label(bar, (info && info->fw_version) ? info->fw_version : "",
				      UI_COLOR_WHITE, NULL);
	lv_obj_align(status.version, LV_ALIGN_RIGHT_MID, -12, 0);

	/* Update indicator, left of the version; filled in by status_apply_update(). */
	status.update_text = create_label(bar, "", UI_COLOR_WHITE, &saficharge_font_small_12);
	status.update_icon = create_label(bar, "", UI_COLOR_WHITE, NULL);
	status_create_download_icon(bar);
	status_create_chip_icon(bar);
}

static void translate_y_anim_cb(void *var, int32_t value)
{
	lv_obj_set_style_translate_y(static_cast<lv_obj_t *>(var), value, LV_PART_MAIN);
}

/* Endless down/up bob of the download arrow (the tray stays put). Deleted with the screen. */
static void status_start_update_bob(lv_obj_t *arrow)
{
	lv_anim_t anim;

	lv_anim_init(&anim);
	lv_anim_set_var(&anim, arrow);
	lv_anim_set_exec_cb(&anim, translate_y_anim_cb);
	lv_anim_set_values(&anim, 0, STATUS_BOB_PX);
	lv_anim_set_duration(&anim, STATUS_BOB_MS);
	lv_anim_set_reverse_duration(&anim, STATUS_BOB_MS);
	lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
	lv_anim_set_path_cb(&anim, lv_anim_path_ease_in_out);
	lv_anim_start(&anim);
}

static void status_stop_update_bob(lv_obj_t *arrow)
{
	lv_anim_delete(arrow, translate_y_anim_cb);
	lv_obj_set_style_translate_y(arrow, 0, LV_PART_MAIN);
}

/*
 * Status bar update indicator. Call with the LVGL lock held and a page with a
 * status bar shown.
 *   no update      -> faded chip with a tick (up to date)
 *   downloading    -> tray with a bobbing arrow + "NN%"
 *   100% / ready   -> yellow refresh icon (ready to install)
 */
static void status_apply_update(bool available, uint8_t percent)
{
	if (percent > 100) {
		percent = 100;
	}

	enum status_update_state state = !available   ? STATUS_UPDATE_NONE
					 : percent >= 100 ? STATUS_UPDATE_READY
							  : STATUS_UPDATE_DOWNLOADING;

	if (state == status.update_state &&
	    (state != STATUS_UPDATE_DOWNLOADING || percent == status.update_percent)) {
		return;
	}

	const bool was_downloading = (status.update_state == STATUS_UPDATE_DOWNLOADING);

	status.update_state = state;
	status.update_percent = percent;

	lv_obj_t *text = status.update_text;

	/* One icon per state */
	lv_obj_set_flag(status.chip_icon, LV_OBJ_FLAG_HIDDEN, state != STATUS_UPDATE_NONE);
	lv_obj_set_flag(status.dl_icon, LV_OBJ_FLAG_HIDDEN, state != STATUS_UPDATE_DOWNLOADING);
	lv_obj_set_flag(text, LV_OBJ_FLAG_HIDDEN, state != STATUS_UPDATE_DOWNLOADING);
	lv_obj_set_flag(status.update_icon, LV_OBJ_FLAG_HIDDEN, state != STATUS_UPDATE_READY);

	if (state == STATUS_UPDATE_DOWNLOADING && !was_downloading) {
		status_start_update_bob(status.dl_arrow);
	} else if (state != STATUS_UPDATE_DOWNLOADING && was_downloading) {
		status_stop_update_bob(status.dl_arrow);
	}

	/* Right to left: version, [percentage], icon */
	switch (state) {
	case STATUS_UPDATE_DOWNLOADING:
		lv_label_set_text_fmt(text, "%u%%", (unsigned int)percent);
		lv_obj_align_to(text, status.version, LV_ALIGN_OUT_LEFT_MID, -10, 0);
		lv_obj_align_to(status.dl_icon, text, LV_ALIGN_OUT_LEFT_MID, -5, 0);
		break;
	case STATUS_UPDATE_READY:
		lv_label_set_text(status.update_icon, LV_SYMBOL_REFRESH);
		lv_obj_set_style_text_color(status.update_icon, lv_color_hex(UI_COLOR_YELLOW),
					    LV_PART_MAIN);
		lv_obj_align_to(status.update_icon, status.version, LV_ALIGN_OUT_LEFT_MID, -10, 0);
		break;
	case STATUS_UPDATE_NONE:
	default:
		lv_obj_align_to(status.chip_icon, status.version, LV_ALIGN_OUT_LEFT_MID, -10, 0);
		break;
	}
}

/* Call with the LVGL lock held and a page with a status bar shown. */
static void status_apply_online(bool online)
{
	if (!label_update(status.link, online ? "Online" : "Offline")) {
		return;
	}

	for (int i = 0; i < 4; i++) {
		lv_obj_set_style_bg_opa(status.signal_bars[i],
					(online || i == 0) ? LV_OPA_COVER : LV_OPA_30, LV_PART_MAIN);
	}
}

/* ------------------------------------------------------------------------- */
/* Shared page parts                                                          */
/* ------------------------------------------------------------------------- */

/* Banknote icon: outlined note with a coin in the middle and a dot either side. */
static lv_obj_t *create_banknote(lv_obj_t *parent, int32_t w, int32_t h, int32_t stroke,
				 int32_t coin_d, int32_t dot_d, int32_t dot_ofs)
{
	lv_obj_t *note = create_outline(parent, UI_COLOR_YELLOW, stroke, 4);
	lv_obj_set_size(note, w, h);

	lv_obj_t *coin = create_outline(note, UI_COLOR_YELLOW, stroke, LV_RADIUS_CIRCLE);
	lv_obj_set_size(coin, coin_d, coin_d);
	lv_obj_center(coin);

	for (int side = -1; side <= 1; side += 2) {
		lv_obj_t *dot = create_box(note, UI_COLOR_YELLOW, LV_OPA_COVER, LV_RADIUS_CIRCLE);
		lv_obj_set_size(dot, dot_d, dot_d);
		lv_obj_align(dot, LV_ALIGN_CENTER, side * dot_ofs, 0);
	}

	return note;
}

/* Sit the "kWh" unit on the baseline of the readout value, to its right. */
static void align_value_unit(lv_obj_t *value, lv_obj_t *unit)
{
	lv_obj_align_to(unit, value, LV_ALIGN_OUT_RIGHT_BOTTOM, 4, VALUE_UNIT_BASELINE_FIX);
}

/*
 * White card with a bolt badge on its top edge, a dark readout panel with a
 * right-aligned "--.-- kWh", optionally three dots, and a caption. Returns the card.
 * @p dots, if not NULL, receives the CARD_DOT_COUNT dot objects (left to right).
 * Without dots the caption moves up into their place, so the card can be shorter.
 */
static lv_obj_t *create_readout_card(lv_obj_t *screen, int32_t x, int32_t y, int32_t w,
				     int32_t h, int32_t panel_w, const char *caption_text,
				     lv_obj_t **value, lv_obj_t **unit, bool show_dots,
				     lv_obj_t **dots)
{
	lv_obj_t *card = create_outline(screen, UI_COLOR_INK, CARD_BORDER, CARD_RADIUS);
	lv_obj_set_style_bg_color(card, lv_color_hex(UI_COLOR_WHITE), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_size(card, w, h);
	lv_obj_set_pos(card, x, y);

	/* Badge straddles the card's top edge, so it is a sibling drawn after the card. */
	lv_obj_t *badge = create_box(screen, UI_COLOR_INK, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(badge, CARD_BADGE_D, CARD_BADGE_D);
	lv_obj_set_pos(badge, x + (w - CARD_BADGE_D) / 2, y + CARD_BORDER - CARD_BADGE_D / 2);

	lv_obj_t *bolt = create_label(badge, LV_SYMBOL_CHARGE, UI_COLOR_YELLOW,
				      &saficharge_font_icon_22);
	lv_obj_center(bolt);

	lv_obj_t *panel = create_box(card, UI_COLOR_INK, LV_OPA_COVER, 8);
	lv_obj_set_size(panel, panel_w, CARD_PANEL_H);
	lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, CARD_PANEL_Y);

	/* Value + unit live in a content-sized group, right-aligned in the panel. */
	lv_obj_t *readout = create_box(panel, 0, LV_OPA_TRANSP, 0);
	lv_obj_set_size(readout, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	lv_obj_align(readout, LV_ALIGN_RIGHT_MID, -CARD_PANEL_PAD_R, 0);

	*value = create_label(readout, "--.--", UI_COLOR_YELLOW, &saficharge_font_value_30);
	*unit = create_label(readout, "kWh", UI_COLOR_WHITE, NULL);
	align_value_unit(*value, *unit);

	/* Activity dots */
	for (int i = 0; show_dots && i < CARD_DOT_COUNT; i++) {
		lv_obj_t *dot = create_box(card, UI_COLOR_DOT_IDLE, LV_OPA_COVER, LV_RADIUS_CIRCLE);
		lv_obj_set_size(dot, CARD_DOT_D, CARD_DOT_D);
		lv_obj_align(dot, LV_ALIGN_TOP_MID, (i - 1) * (CARD_DOT_D + CARD_DOT_GAP), CARD_DOTS_Y);
		if (dots != NULL) {
			/* Animated dot: glow geometry is fixed up front (so LVGL reserves
			 * the extra draw area); the chase only changes its opacity.
			 */
			lv_obj_set_style_shadow_color(dot, lv_color_hex(UI_COLOR_DOT_ACTIVE),
						      LV_PART_MAIN);
			lv_obj_set_style_shadow_width(dot, DOT_GLOW_W, LV_PART_MAIN);
			lv_obj_set_style_shadow_spread(dot, DOT_GLOW_SPREAD, LV_PART_MAIN);
			lv_obj_set_style_shadow_opa(dot, LV_OPA_TRANSP, LV_PART_MAIN);
			dots[i] = dot;
		}
	}

	lv_obj_t *caption = create_label(card, caption_text, UI_COLOR_TEXT, NULL);
	lv_obj_set_style_text_letter_space(caption, 2, LV_PART_MAIN);
	lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, show_dots ? CARD_CAPTION_Y : CARD_DOTS_Y);

	return card;
}

/* Grey "S/N" + serial number in the bottom-right corner. */
static void create_serial(lv_obj_t *screen, const display_ui_home_info_t *info)
{
	char text[48];

	snprintk(text, sizeof(text), "#%06X S/N# %s", UI_COLOR_SN_LABEL,
		 (info && info->serial) ? info->serial : "--");
	lv_obj_t *sn = create_label(screen, text, UI_COLOR_INK, NULL);
	lv_label_set_recolor(sn, true);
	lv_obj_align(sn, LV_ALIGN_BOTTOM_RIGHT, -SERIAL_MARGIN, -SERIAL_MARGIN);
}

/* Meter reading: 2 decimals while it fits the panel, then trade decimals for digits. */
static void format_kwh(double kwh, char *text, size_t size)
{
	if (!isfinite(kwh)) {
		snprintk(text, size, "--.--");
	} else if (fabs(kwh) < 1000.0) {
		snprintk(text, size, "%.2f", kwh);
	} else if (fabs(kwh) < 10000.0) {
		snprintk(text, size, "%.1f", kwh);
	} else {
		snprintk(text, size, "%.0f", kwh);
	}
}

/* Price: whole shillings without decimals ("72"), otherwise 2 decimals ("72.50"). */
static void format_price(double price, char *text, size_t size)
{
	if (!isfinite(price) || price < 0.0) {
		snprintk(text, size, "--");
	} else if (fabs(price - round(price)) < 0.005 || price >= 1000.0) {
		snprintk(text, size, "%.0f", price);
	} else {
		snprintk(text, size, "%.2f", price);
	}
}

/* Amount with thousands separators: "1,028.16"; whole shillings from 10,000 up. */
static void format_amount(double amount, char *text, size_t size)
{
	if (!isfinite(amount) || amount < 0.0 || amount >= 10000000.0) {
		snprintk(text, size, "--");
		return;
	}

	const bool decimals = amount < 10000.0;
	uint32_t cents = (uint32_t)lround(amount * 100.0);

	if (!decimals) {
		cents = (cents + 50U) / 100U * 100U;
	}

	char digits[12];
	char grouped[16];
	const int n = snprintk(digits, sizeof(digits), "%u", (unsigned int)(cents / 100U));
	size_t o = 0;

	for (int i = 0; i < n; i++) {
		if (i > 0 && (n - i) % 3 == 0) {
			grouped[o++] = ',';
		}
		grouped[o++] = digits[i];
	}
	grouped[o] = '\0';

	if (decimals) {
		snprintk(text, size, "%s.%02u", grouped, (unsigned int)(cents % 100U));
	} else {
		snprintk(text, size, "%s", grouped);
	}
}

/* ------------------------------------------------------------------------- */
/* Home page                                                                  */
/* ------------------------------------------------------------------------- */

static void home_align_price_unit(void)
{
	lv_obj_align_to(home.price_unit, home.price_value, LV_ALIGN_OUT_RIGHT_BOTTOM,
			HOME_PRICE_UNIT_GAP, PRICE_UNIT_BASELINE_FIX);
}

/* Dark pill: banknote icon, price per kWh and "KSh / kWh". */
static void home_create_price_pill(lv_obj_t *screen)
{
	lv_obj_t *pill = create_box(screen, UI_COLOR_INK, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(pill, HOME_PRICE_W, HOME_PRICE_H);
	lv_obj_align(pill, LV_ALIGN_TOP_MID, 0, HOME_PRICE_Y);

	/* Icon + value + unit form a content-sized group that stays centred in the pill. */
	lv_obj_t *group = create_box(pill, 0, LV_OPA_TRANSP, 0);
	lv_obj_set_size(group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	lv_obj_center(group);

	/* Banknote, vertically centred on the value's line */
	const int32_t note_w = 44;
	const int32_t note_h = 28;
	lv_obj_t *note = create_banknote(group, note_w, note_h, 3, 12, 4, 12);
	lv_obj_set_pos(note, 0, (lv_font_get_line_height(&saficharge_font_price_52) - note_h) / 2);

	home.price_value = create_label(group, "--", UI_COLOR_YELLOW, &saficharge_font_price_52);
	lv_obj_set_pos(home.price_value, note_w + HOME_NOTE_GAP, 0);

	home.price_unit = create_label(group, "KSh / kWh", UI_COLOR_WHITE,
				       &saficharge_font_text_20);
	home_align_price_unit();
}

/* Everything the home and home error pages have in common. Call with the LVGL lock held. */
static lv_obj_t *home_create(const display_ui_home_info_t *info)
{
	lv_obj_t *screen = begin_page(SAFICHARGE_COLOR_SECONDARY);

	status_create(screen, info);
	home_create_price_pill(screen);
	create_readout_card(screen, (UI_SCREEN_W - HOME_CARD_W) / 2, HOME_CARD_Y, HOME_CARD_W,
			    CARD_H, HOME_PANEL_W, "METER READING", &home.value, &home.unit, true,
			    meter_dots.dots);

	create_serial(screen, info);
	status_apply_online(false);
	status_apply_update(false, 0);

	return screen;
}

static void opa_anim_cb(void *var, int32_t value)
{
	lv_obj_set_style_opa(static_cast<lv_obj_t *>(var), (lv_opa_t)value, LV_PART_MAIN);
}

/* Red triangle with a white "!", fading out and in endlessly, and a steady caption. */
static void home_create_error(lv_obj_t *screen)
{
	const int32_t icon_w = saficharge_icon_warning.header.w;

	lv_obj_t *icon = lv_image_create(screen);
	lv_image_set_src(icon, &saficharge_icon_warning);
	lv_obj_set_style_image_recolor(icon, lv_color_hex(UI_COLOR_RED), LV_PART_MAIN);
	lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_pos(icon, HOME_ERR_ICON_X, HOME_ERR_ICON_Y);

	/* Children of the icon, so that they fade with it */
	lv_obj_t *bar = create_box(icon, UI_COLOR_WHITE, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(bar, HOME_ERR_MARK_W, HOME_ERR_MARK_BAR_H);
	lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, HOME_ERR_MARK_BAR_Y);

	lv_obj_t *dot = create_box(icon, UI_COLOR_WHITE, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(dot, HOME_ERR_MARK_W, HOME_ERR_MARK_W);
	lv_obj_align(dot, LV_ALIGN_TOP_MID, 0, HOME_ERR_MARK_DOT_Y);

	lv_obj_t *text = create_label(screen, "Charger error", UI_COLOR_RED_TEXT,
				      &saficharge_font_text_14);
	lv_obj_align(text, LV_ALIGN_TOP_MID, HOME_ERR_ICON_X + icon_w / 2 - UI_SCREEN_W / 2,
		     HOME_ERR_TEXT_Y);

	lv_anim_t anim;
	lv_anim_init(&anim);
	lv_anim_set_var(&anim, icon);
	lv_anim_set_exec_cb(&anim, opa_anim_cb);
	lv_anim_set_values(&anim, LV_OPA_COVER, LV_OPA_TRANSP);
	lv_anim_set_duration(&anim, HOME_ERR_BLINK_MS);
	lv_anim_set_reverse_duration(&anim, HOME_ERR_BLINK_MS);
	lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
	lv_anim_set_path_cb(&anim, lv_anim_path_ease_in_out);
	lv_anim_start(&anim);
}

void display_ui_show_home_page(const display_ui_home_info_t *info)
{
	lvgl_lock();

	home_create(info);
	end_page("Home");

	lvgl_unlock();
}

void display_ui_show_home_error_page(const display_ui_home_info_t *info)
{
	lvgl_lock();

	home_create_error(home_create(info));
	end_page("Home error");

	lvgl_unlock();
}

void display_ui_home_update(double meter_kwh, double price_kwh, bool online,
			    bool update_available, uint8_t update_percent)
{
	char kwh_text[16];
	char price_text[16];

	format_kwh(meter_kwh, kwh_text, sizeof(kwh_text));
	format_price(price_kwh, price_text, sizeof(price_text));

	lvgl_lock();

	if (home.value == NULL) {
		lvgl_unlock();
		return;
	}

	if (label_update(home.value, kwh_text)) {
		align_value_unit(home.value, home.unit);
	}

	if (label_update(home.price_value, price_text)) {
		home_align_price_unit();
	}

	status_apply_online(online);
	status_apply_update(update_available, update_percent);

	lvgl_unlock();
}

/* Show a dot at @p level of green: 0 = grey, no glow; 255 = full green with glow. */
static void dot_set_level(lv_obj_t *dot, int32_t level)
{
	lv_obj_set_style_bg_color(dot,
				  lv_color_mix(lv_color_hex(UI_COLOR_DOT_ACTIVE),
					       lv_color_hex(UI_COLOR_DOT_IDLE), (uint8_t)level),
				  LV_PART_MAIN);
	lv_obj_set_style_shadow_opa(dot, (lv_opa_t)(level * DOT_GLOW_OPA / 255), LV_PART_MAIN);
}

/* Smoothstep easing: 0..span -> 0..255, slow at both ends. */
static int32_t ease_level(int32_t t, int32_t span)
{
	if (t <= 0) {
		return 0;
	}
	if (t >= span) {
		return 255;
	}

	/* 255 * x^2 * (3 - 2x) with x = t / span, in integers */
	const int64_t x = ((int64_t)t << 10) / span; /* 0..1024 */

	return (int32_t)((255 * x * x * (3 * 1024 - 2 * x)) >> 30);
}

/* The whole chase from elapsed ms; one animation drives all three dots. */
static void dot_chase_anim_cb(void *var, int32_t ms)
{
	/* The chase runs on dots[0]; anything else is a stale run from an old page */
	if (var == NULL || var != meter_dots.dots[0]) {
		return;
	}

	for (int i = 0; i < CARD_DOT_COUNT; i++) {
		int32_t level = ease_level(ms - i * DOT_STAGGER_MS, DOT_FADE_IN_MS);

		if (ms >= DOT_FADE_OUT_START_MS) {
			level = 255 - ease_level(ms - DOT_FADE_OUT_START_MS, DOT_FADE_OUT_MS);
		}

		dot_set_level(meter_dots.dots[i], level);
	}
}

static void dot_chase_start(void);

/* A reading arrived mid-chase: play once more now that this one has ended. */
static void dot_chase_completed_cb(lv_anim_t *anim)
{
	ARG_UNUSED(anim);

	if (meter_dots.chase_pending && meter_dots.dots[0] != NULL) {
		meter_dots.chase_pending = false;
		dot_chase_start();
	}
}

static void dot_chase_start(void)
{
	lv_anim_t anim;

	lv_anim_init(&anim);
	lv_anim_set_var(&anim, meter_dots.dots[0]);
	lv_anim_set_exec_cb(&anim, dot_chase_anim_cb);
	lv_anim_set_values(&anim, 0, DOT_CHASE_MS);
	lv_anim_set_duration(&anim, DOT_CHASE_MS);
	lv_anim_set_path_cb(&anim, lv_anim_path_linear);
	lv_anim_set_completed_cb(&anim, dot_chase_completed_cb);
	lv_anim_start(&anim);
}

void display_ui_meter_received(void)
{
	lvgl_lock();

	if (meter_dots.dots[0] != NULL) {
		/* Never cut a chase short: a reading during one is played right after it. */
		if (lv_anim_get(meter_dots.dots[0], dot_chase_anim_cb) != NULL) {
			meter_dots.chase_pending = true;
		} else {
			dot_chase_start();
		}
	}

	lvgl_unlock();
}

/* ------------------------------------------------------------------------- */
/* Charging page                                                              */
/* ------------------------------------------------------------------------- */

/* Fade a battery bar between filled (255) and empty (0). */
static void bar_blink_anim_cb(void *var, int32_t value)
{
	lv_obj_set_style_bg_color(static_cast<lv_obj_t *>(var),
				  lv_color_mix(lv_color_hex(SAFICHARGE_COLOR_PRIMARY),
					       lv_color_hex(UI_COLOR_BAR_EMPTY), (uint8_t)value),
				  LV_PART_MAIN);
}

static void charging_start_blink(lv_obj_t *bar)
{
	lv_anim_t anim;

	lv_anim_init(&anim);
	lv_anim_set_var(&anim, bar);
	lv_anim_set_exec_cb(&anim, bar_blink_anim_cb);
	lv_anim_set_values(&anim, LV_OPA_COVER, LV_OPA_TRANSP);
	lv_anim_set_duration(&anim, CHG_BLINK_MS);
	lv_anim_set_reverse_duration(&anim, CHG_BLINK_MS);
	lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
	lv_anim_set_path_cb(&anim, lv_anim_path_ease_in_out);
	lv_anim_start(&anim);
}

/* Battery geometry, so the charging and charge complete pages can size it differently. */
struct battery_geom {
	int32_t x, y, w, h;   /* body */
	int32_t border, radius, pad;
	int32_t cap_w, cap_h; /* terminal on top; tucks 2 px under the body's border */
	int32_t gap, bar_radius;
};

/* Battery: dark outline with a terminal on top and CHG_BAR_COUNT empty bars;
 * @p bars receives them bottom to top.
 */
static void create_battery(lv_obj_t *screen, const struct battery_geom *g, lv_obj_t **bars)
{
	/* Terminal first, so the body's border covers its bottom edge */
	lv_obj_t *cap = create_box(screen, UI_COLOR_INK, LV_OPA_COVER, 3);
	lv_obj_set_size(cap, g->cap_w, g->cap_h);
	lv_obj_set_pos(cap, g->x + (g->w - g->cap_w) / 2, g->y - g->cap_h + 2);

	lv_obj_t *body = create_outline(screen, UI_COLOR_INK, g->border, g->radius);
	lv_obj_set_style_bg_color(body, lv_color_hex(UI_COLOR_WHITE), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(body, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_pad_all(body, g->pad, LV_PART_MAIN);
	lv_obj_set_size(body, g->w, g->h);
	lv_obj_set_pos(body, g->x, g->y);

	const int32_t inner_w = g->w - 2 * (g->border + g->pad);
	const int32_t inner_h = g->h - 2 * (g->border + g->pad);
	const int32_t bar_h = (inner_h - (CHG_BAR_COUNT - 1) * g->gap) / CHG_BAR_COUNT;

	for (int i = 0; i < CHG_BAR_COUNT; i++) {
		lv_obj_t *bar = create_box(body, UI_COLOR_BAR_EMPTY, LV_OPA_COVER, g->bar_radius);
		lv_obj_set_size(bar, inner_w, bar_h);
		lv_obj_set_pos(bar, 0, inner_h - (i + 1) * bar_h - i * g->gap);
		bars[i] = bar;
	}
}

static void charging_create_battery(lv_obj_t *screen)
{
	static const struct battery_geom geom = {
		.x = CHG_BATT_X, .y = CHG_BATT_Y, .w = CHG_BATT_W, .h = CHG_BATT_H,
		.border = CHG_BATT_BORDER, .radius = CHG_BATT_RADIUS, .pad = CHG_BATT_PAD,
		.cap_w = CHG_CAP_W, .cap_h = CHG_CAP_H,
		.gap = CHG_BAR_GAP, .bar_radius = CHG_BAR_RADIUS,
	};

	create_battery(screen, &geom, charging.bars);
}

/* Dark card: banknote, "KSh" + amount, and "AMOUNT · <price>/KWH" below. */
static void charging_create_amount_card(lv_obj_t *screen)
{
	lv_obj_t *card = create_box(screen, UI_COLOR_INK, LV_OPA_COVER, CARD_RADIUS);
	lv_obj_set_size(card, CHG_RIGHT_W, CHG_AMOUNT_H);
	lv_obj_set_pos(card, CHG_RIGHT_X, CHG_AMOUNT_Y);

	lv_obj_t *note = create_banknote(card, 34, 22, 2, 9, 3, 10);
	lv_obj_align(note, LV_ALIGN_LEFT_MID, CHG_AMOUNT_PAD, 0);

	charging.amount_value = create_label(card, "--", UI_COLOR_YELLOW, &saficharge_font_value_30);
	lv_obj_align(charging.amount_value, LV_ALIGN_TOP_RIGHT, -CHG_AMOUNT_PAD, CHG_AMOUNT_VALUE_Y);

	charging.amount_ksh = create_label(card, "KSh", UI_COLOR_WHITE, &saficharge_font_text_20);

	charging.amount_caption = create_label(card, "", UI_COLOR_WHITE, &saficharge_font_small_12);
	lv_obj_set_style_text_opa(charging.amount_caption, LV_OPA_80, LV_PART_MAIN);
	lv_obj_set_style_text_letter_space(charging.amount_caption, 1, LV_PART_MAIN);
	lv_obj_align(charging.amount_caption, LV_ALIGN_TOP_RIGHT, -CHG_AMOUNT_PAD,
		     CHG_AMOUNT_CAPTION_Y);
}

/* "KSh" sits left of the amount, on its baseline. The amount itself stays right-aligned. */
static void charging_align_ksh(void)
{
	lv_obj_align_to(charging.amount_ksh, charging.amount_value, LV_ALIGN_OUT_LEFT_BOTTOM,
			-CHG_AMOUNT_KSH_GAP, VALUE_KSH_BASELINE_FIX);
}

/* Call with the LVGL lock held and the charging page shown. */
static void charging_apply_battery(uint8_t level, bool full)
{
	if (level < 1) {
		level = 1;
	} else if (level > CHG_BAR_COUNT) {
		level = CHG_BAR_COUNT;
	}
	if (full) {
		level = CHG_BAR_COUNT;
	}

	if (level == charging.level && full == charging.full) {
		return;
	}
	charging.level = level;
	charging.full = full;

	/* Bars below the level are solid; the level's own bar blinks until fully charged. */
	for (int i = 0; i < CHG_BAR_COUNT; i++) {
		lv_obj_t *bar = charging.bars[i];

		lv_anim_delete(bar, bar_blink_anim_cb);
		lv_obj_set_style_bg_color(bar,
					  lv_color_hex(i < level ? SAFICHARGE_COLOR_PRIMARY
								 : UI_COLOR_BAR_EMPTY),
					  LV_PART_MAIN);
	}

	if (!full) {
		charging_start_blink(charging.bars[level - 1]);
	}
}

void display_ui_show_charging_page(const display_ui_home_info_t *info)
{
	lvgl_lock();

	lv_obj_t *screen = begin_page(SAFICHARGE_COLOR_SECONDARY);

	status_create(screen, info);
	charging_create_battery(screen);
	create_readout_card(screen, CHG_RIGHT_X, CHG_ENERGY_Y, CHG_RIGHT_W, CARD_H,
			    CHG_ENERGY_PANEL_W, "ENERGY THIS SESSION", &charging.energy_value,
			    &charging.energy_unit, true, meter_dots.dots);
	charging_create_amount_card(screen);
	create_serial(screen, info);

	status_apply_online(false);
	status_apply_update(false, 0);
	charging_apply_battery(1, false);
	charging_align_ksh();
	lv_label_set_text(charging.amount_caption, "AMOUNT \xC2\xB7 --/KWH");

	end_page("Charging");

	lvgl_unlock();
}

void display_ui_charging_update(uint8_t battery_level, bool fully_charged, double energy_kwh,
				double amount_ksh, double price_kwh, bool online,
				bool update_available, uint8_t update_percent)
{
	char energy_text[16];
	char amount_text[24];
	char price_text[16];
	char caption_text[40];

	format_kwh(energy_kwh, energy_text, sizeof(energy_text));
	format_amount(amount_ksh, amount_text, sizeof(amount_text));
	format_price(price_kwh, price_text, sizeof(price_text));
	snprintk(caption_text, sizeof(caption_text), "AMOUNT \xC2\xB7 %s/KWH", price_text);

	lvgl_lock();

	if (charging.energy_value == NULL) {
		lvgl_unlock();
		return;
	}

	charging_apply_battery(battery_level, fully_charged);

	if (label_update(charging.energy_value, energy_text)) {
		align_value_unit(charging.energy_value, charging.energy_unit);
	}

	if (label_update(charging.amount_value, amount_text)) {
		charging_align_ksh();
	}

	label_update(charging.amount_caption, caption_text);

	status_apply_online(online);
	status_apply_update(update_available, update_percent);

	lvgl_unlock();
}

/* ------------------------------------------------------------------------- */
/* Charge complete page                                                       */
/* ------------------------------------------------------------------------- */

/* Content-sized, transparent group that does not clip its children. */
static lv_obj_t *create_group(lv_obj_t *parent)
{
	lv_obj_t *group = create_box(parent, 0, LV_OPA_TRANSP, 0);

	lv_obj_set_size(group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	lv_obj_add_flag(group, LV_OBJ_FLAG_OVERFLOW_VISIBLE);

	return group;
}

/* Green banner: tick in a circle and "Charging session completed successfully". */
static void complete_create_banner(lv_obj_t *screen)
{
	lv_obj_t *banner = create_outline(screen, UI_COLOR_GREEN, 2, CMP_BANNER_RADIUS);
	lv_obj_set_style_bg_color(banner, lv_color_hex(UI_COLOR_GREEN_TINT), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(banner, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_size(banner, CMP_BANNER_W, CMP_BANNER_H);
	lv_obj_set_pos(banner, CMP_BANNER_X, CMP_BANNER_Y);

	lv_obj_t *group = create_group(banner);
	lv_obj_center(group);

	lv_obj_t *circle = create_box(group, UI_COLOR_GREEN, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(circle, CMP_BANNER_TICK_D, CMP_BANNER_TICK_D);

	/* LV_SYMBOL_OK is part of the built-in Montserrat 14 */
	lv_obj_t *tick = create_label(circle, LV_SYMBOL_OK, UI_COLOR_WHITE, NULL);
	lv_obj_center(tick);

	lv_obj_t *text = create_label(group, "Charging session completed successfully",
				      UI_COLOR_GREEN_TEXT, &saficharge_font_text_16);
	lv_obj_align_to(text, circle, LV_ALIGN_OUT_RIGHT_MID, CMP_BANNER_GAP, 0);
}

/* Dark card: banknote, "TOTAL", then "KSh" + amount right-aligned. */
static void complete_create_total_card(lv_obj_t *screen)
{
	lv_obj_t *card = create_box(screen, UI_COLOR_INK, LV_OPA_COVER, CARD_RADIUS);
	lv_obj_set_size(card, CMP_RIGHT_W, CMP_TOTAL_H);
	lv_obj_set_pos(card, CMP_RIGHT_X, CMP_TOTAL_Y);

	lv_obj_t *note = create_banknote(card, 34, 22, 2, 9, 3, 10);
	lv_obj_align(note, LV_ALIGN_LEFT_MID, CMP_TOTAL_PAD, 0);

	lv_obj_t *caption = create_label(card, "TOTAL", UI_COLOR_WHITE, &saficharge_font_small_12);
	lv_obj_set_style_text_opa(caption, LV_OPA_80, LV_PART_MAIN);
	lv_obj_set_style_text_letter_space(caption, 1, LV_PART_MAIN);
	lv_obj_align_to(caption, note, LV_ALIGN_OUT_RIGHT_MID, CMP_TOTAL_GAP, 0);

	complete.total_value = create_label(card, "--", UI_COLOR_YELLOW, &saficharge_font_value_24);
	lv_obj_align(complete.total_value, LV_ALIGN_RIGHT_MID, -CMP_TOTAL_PAD, 0);

	complete.total_ksh = create_label(card, "KSh", UI_COLOR_WHITE, &saficharge_font_text_16);
}

/* "KSh" sits left of the amount, on its baseline. The amount stays right-aligned. */
static void complete_align_ksh(void)
{
	lv_obj_align_to(complete.total_ksh, complete.total_value, LV_ALIGN_OUT_LEFT_BOTTOM,
			-CMP_TOTAL_KSH_GAP,
			saficharge_font_text_16.base_line - saficharge_font_value_24.base_line);
}

/* "—— Thank you for using ⚡afivolt ——", centred near the bottom. */
static void complete_create_thanks(lv_obj_t *screen)
{
	lv_obj_t *group = create_group(screen);
	lv_obj_align(group, LV_ALIGN_TOP_MID, 0, CMP_THANKS_Y);

	/* Put both baselines at the same distance from the group's top */
	const int32_t text_base = font_baseline(&saficharge_font_text_16);
	const int32_t mark_base = font_baseline(&saficharge_font_icon_22);
	const int32_t base = LV_MAX(text_base, mark_base);

	lv_obj_t *text = create_label(group, "Thank you for using", UI_COLOR_TEXT,
				      &saficharge_font_text_16);
	lv_obj_set_pos(text, 0, base - text_base);

	lv_obj_t *mark = create_wordmark(group, SAFICHARGE_COLOR_PRIMARY, UI_COLOR_INK);
	lv_obj_align_to(mark, text, LV_ALIGN_OUT_RIGHT_TOP, CMP_THANKS_GAP, text_base - mark_base);

	/* Orange rules either side, level with the middle of the lowercase letters
	 * (x-height is about half the font size, so its middle is ~size/4 above the baseline).
	 */
	for (int side = 0; side < 2; side++) {
		lv_obj_t *rule = create_box(screen, SAFICHARGE_COLOR_PRIMARY, LV_OPA_COVER, 1);
		lv_obj_set_size(rule, CMP_RULE_W, 2);
		lv_obj_align_to(rule, group, side == 0 ? LV_ALIGN_OUT_LEFT_TOP : LV_ALIGN_OUT_RIGHT_TOP,
				side == 0 ? -CMP_RULE_GAP : CMP_RULE_GAP,
				base - saficharge_font_text_16.line_height / 4);
	}
}

/* Call with the LVGL lock held and the charge complete page shown. */
static void complete_apply_battery(uint8_t level)
{
	if (level > CHG_BAR_COUNT) {
		level = CHG_BAR_COUNT;
	}
	if (level == complete.level) {
		return;
	}
	complete.level = level;

	for (int i = 0; i < CHG_BAR_COUNT; i++) {
		lv_obj_set_style_bg_color(complete.bars[i],
					  lv_color_hex(i < level ? UI_COLOR_GREEN : UI_COLOR_BAR_EMPTY),
					  LV_PART_MAIN);
	}
}

void display_ui_show_charge_complete_page(const display_ui_home_info_t *info)
{
	static const struct battery_geom battery = {
		.x = CMP_BATT_X, .y = CMP_BATT_Y, .w = CMP_BATT_W, .h = CMP_BATT_H,
		.border = 4, .radius = 12, .pad = 6,
		.cap_w = 40, .cap_h = 12,
		.gap = 6, .bar_radius = 4,
	};

	lvgl_lock();

	lv_obj_t *screen = begin_page(SAFICHARGE_COLOR_SECONDARY);

	status_create(screen, info);
	complete_create_banner(screen);
	create_battery(screen, &battery, complete.bars);
	create_readout_card(screen, CMP_RIGHT_X, CMP_ENERGY_Y, CMP_RIGHT_W, CMP_ENERGY_H,
			    CMP_ENERGY_PANEL_W, "ENERGY DELIVERED", &complete.energy_value,
			    &complete.energy_unit, false, NULL);
	complete_create_total_card(screen);
	complete_create_thanks(screen);
	create_serial(screen, info);

	status_apply_online(false);
	status_apply_update(false, 0);
	complete.level = 0xFF;
	complete_apply_battery(CHG_BAR_COUNT);
	complete_align_ksh();

	end_page("Charge complete");

	lvgl_unlock();
}

void display_ui_charge_complete_update(uint8_t battery_level, double energy_kwh,
				       double amount_ksh, bool online, bool update_available,
				       uint8_t update_percent)
{
	char energy_text[16];
	char amount_text[24];

	format_kwh(energy_kwh, energy_text, sizeof(energy_text));
	format_amount(amount_ksh, amount_text, sizeof(amount_text));

	lvgl_lock();

	if (complete.energy_value == NULL) {
		lvgl_unlock();
		return;
	}

	complete_apply_battery(battery_level);

	if (label_update(complete.energy_value, energy_text)) {
		align_value_unit(complete.energy_value, complete.energy_unit);
	}

	if (label_update(complete.total_value, amount_text)) {
		complete_align_ksh();
	}

	status_apply_online(online);
	status_apply_update(update_available, update_percent);

	lvgl_unlock();
}

/* ------------------------------------------------------------------------- */
/* Error page                                                                 */
/* ------------------------------------------------------------------------- */

/* Red banner: "!" in a circle and "Error during charging". */
static void error_create_banner(lv_obj_t *screen)
{
	lv_obj_t *banner = create_outline(screen, UI_COLOR_RED, 2, CMP_BANNER_RADIUS);
	lv_obj_set_style_bg_color(banner, lv_color_hex(UI_COLOR_RED_TINT), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(banner, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_size(banner, ERR_W, ERR_BANNER_H);
	lv_obj_set_pos(banner, ERR_X, ERR_BANNER_Y);

	lv_obj_t *group = create_group(banner);
	lv_obj_center(group);

	lv_obj_t *circle = create_box(group, UI_COLOR_RED, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(circle, ERR_BANNER_ICON_D, ERR_BANNER_ICON_D);

	lv_obj_t *mark = create_label(circle, "!", UI_COLOR_WHITE, &saficharge_font_text_20);
	lv_obj_center(mark);

	lv_obj_t *text = create_label(group, "Error during charging", UI_COLOR_RED_TEXT,
				      &saficharge_font_text_20);
	lv_obj_align_to(text, circle, LV_ALIGN_OUT_RIGHT_MID, ERR_BANNER_GAP, 0);
}

/* BMS icon: a dark battery on its side with an orange pulse across it. The pulse is
 * drawn with 2 px boxes (lv_line is disabled to save flash).
 */
static void error_create_bms_icon(lv_obj_t *card)
{
	/* Pulse inside the body's border, (x, y, w, h); interior is 30x16 */
	static const struct {
		int8_t x, y, w, h;
	} pulse[] = {
		{3, 7, 7, 2},   /* flat */
		{9, 2, 2, 7},   /* up */
		{9, 2, 5, 2},
		{12, 2, 2, 12}, /* down */
		{12, 12, 5, 2},
		{15, 7, 2, 7},  /* back up */
		{15, 7, 12, 2}, /* flat */
	};

	lv_obj_t *icon = create_group(card);
	lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, ERR_BMS_ICON_Y);

	lv_obj_t *body = create_outline(icon, UI_COLOR_INK, ERR_BMS_BORDER, 4);
	lv_obj_set_size(body, ERR_BMS_W, ERR_BMS_H);

	lv_obj_t *nub = create_box(icon, UI_COLOR_INK, LV_OPA_COVER, 1);
	lv_obj_set_size(nub, ERR_BMS_NUB_W, ERR_BMS_NUB_H);
	lv_obj_set_pos(nub, ERR_BMS_W - 1, (ERR_BMS_H - ERR_BMS_NUB_H) / 2);

	for (size_t i = 0; i < ARRAY_SIZE(pulse); i++) {
		lv_obj_t *seg = create_box(body, SAFICHARGE_COLOR_PRIMARY, LV_OPA_COVER, 0);
		lv_obj_set_pos(seg, pulse[i].x, pulse[i].y);
		lv_obj_set_size(seg, pulse[i].w, pulse[i].h);
	}
}

/* Device card @p index: icon (glyph, or the battery if @p icon is NULL), name, state
 * and a badge on the top-right corner. The state text and badge icon start empty;
 * error_apply_device() fills them in.
 */
static void error_create_device_card(lv_obj_t *screen, int index, const char *icon,
				     const char *name)
{
	const int32_t x = ERR_X + index * (ERR_CARD_W + ERR_CARD_GAP);

	lv_obj_t *card = create_outline(screen, UI_COLOR_INK, CARD_BORDER, CARD_RADIUS);
	lv_obj_set_style_bg_color(card, lv_color_hex(UI_COLOR_WHITE), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_size(card, ERR_CARD_W, ERR_CARD_H);
	lv_obj_set_pos(card, x, ERR_CARD_Y);

	if (icon != NULL) {
		lv_obj_t *glyph = create_label(card, icon, UI_COLOR_INK, &saficharge_font_icon_26);
		lv_obj_align(glyph, LV_ALIGN_TOP_MID, 0, ERR_CARD_ICON_Y);
	} else {
		error_create_bms_icon(card);
	}

	lv_obj_t *label = create_label(card, name, UI_COLOR_INK, &saficharge_font_text_14);
	lv_obj_align(label, LV_ALIGN_TOP_MID, 0, ERR_CARD_NAME_Y);

	/* lv_obj_align() keeps the state centred when its text changes length */
	lv_obj_t *state = create_label(card, "", UI_COLOR_GREEN_TEXT, &saficharge_font_small_12);
	lv_obj_set_style_text_letter_space(state, 1, LV_PART_MAIN);
	lv_obj_align(state, LV_ALIGN_TOP_MID, 0, ERR_CARD_STATE_Y);

	/* Badge straddles the card's corner, so it is a sibling drawn after the card. */
	lv_obj_t *badge = create_box(screen, UI_COLOR_GREEN, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_style_border_color(badge, lv_color_hex(SAFICHARGE_COLOR_SECONDARY), LV_PART_MAIN);
	lv_obj_set_style_border_width(badge, ERR_BADGE_BORDER, LV_PART_MAIN);
	lv_obj_set_size(badge, ERR_BADGE_D, ERR_BADGE_D);
	lv_obj_set_pos(badge, x + ERR_CARD_W - ERR_BADGE_INSET - ERR_BADGE_D / 2,
		       ERR_CARD_Y + CARD_BORDER - ERR_BADGE_D / 2);

	/* LV_SYMBOL_OK / LV_SYMBOL_CLOSE are part of the built-in Montserrat 14 */
	lv_obj_t *badge_icon = create_label(badge, "", UI_COLOR_WHITE, NULL);
	lv_obj_center(badge_icon);

	error_page.cards[index] = card;
	error_page.badges[index] = badge;
	error_page.badge_icons[index] = badge_icon;
	error_page.states[index] = state;
}

/* OK: dark card, green tick, green "OK". Fault: red card, red X, red "FAULT".
 * Call with the LVGL lock held and the error page shown.
 */
static void error_apply_device(int index, bool ok)
{
	const enum error_device_state state = ok ? ERROR_DEVICE_OK : ERROR_DEVICE_FAULT;

	if (state == error_page.state[index]) {
		return;
	}
	error_page.state[index] = state;

	lv_obj_set_style_border_color(error_page.cards[index],
				      lv_color_hex(ok ? UI_COLOR_INK : UI_COLOR_RED), LV_PART_MAIN);
	lv_obj_set_style_bg_color(error_page.badges[index],
				  lv_color_hex(ok ? UI_COLOR_GREEN : UI_COLOR_RED), LV_PART_MAIN);
	lv_label_set_text(error_page.badge_icons[index], ok ? LV_SYMBOL_OK : LV_SYMBOL_CLOSE);
	lv_label_set_text(error_page.states[index], ok ? "OK" : "FAULT");
	lv_obj_set_style_text_color(error_page.states[index],
				    lv_color_hex(ok ? UI_COLOR_GREEN_TEXT : UI_COLOR_RED_TEXT),
				    LV_PART_MAIN);
}

/* Dark panel: "Please contact" over "⚡afivolt support" on the left, a yellow phone
 * badge and the number on the right.
 */
static void error_create_support_panel(lv_obj_t *screen, const char *support_phone)
{
	lv_obj_t *panel = create_box(screen, UI_COLOR_INK, LV_OPA_COVER, CARD_RADIUS);
	lv_obj_set_size(panel, ERR_W, ERR_SUPPORT_H);
	lv_obj_set_pos(panel, ERR_X, ERR_SUPPORT_Y);

	lv_obj_t *contact = create_label(panel, "Please contact", UI_COLOR_WHITE,
					 &saficharge_font_text_14);
	lv_obj_set_style_text_opa(contact, LV_OPA_80, LV_PART_MAIN);
	lv_obj_set_pos(contact, ERR_SUPPORT_PAD, ERR_SUPPORT_TEXT_Y);

	lv_obj_t *mark = create_wordmark(panel, UI_COLOR_YELLOW, UI_COLOR_WHITE);
	lv_obj_align_to(mark, contact, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);

	/* Same font as the wordmark's "afivolt" and both at the wordmark's bottom: one baseline */
	lv_obj_t *support = create_label(panel, "support", UI_COLOR_WHITE, &saficharge_font_text_20);
	lv_obj_align_to(support, mark, LV_ALIGN_OUT_RIGHT_BOTTOM, ERR_SUPPORT_WORD_GAP, 0);

	lv_obj_t *number = create_label(panel,
					(support_phone && support_phone[0]) ? support_phone : "--",
					UI_COLOR_YELLOW, &saficharge_font_value_22);
	lv_obj_align(number, LV_ALIGN_RIGHT_MID, -ERR_SUPPORT_PAD, 0);

	lv_obj_t *circle = create_box(panel, UI_COLOR_YELLOW, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(circle, ERR_PHONE_D, ERR_PHONE_D);
	lv_obj_align_to(circle, number, LV_ALIGN_OUT_LEFT_MID, -ERR_PHONE_GAP, 0);

	lv_obj_t *phone = create_label(circle, SAFICHARGE_SYMBOL_PHONE, UI_COLOR_INK,
				       &saficharge_font_icon_22);
	lv_obj_center(phone);
}

void display_ui_show_error_page(const display_ui_home_info_t *info, const char *support_phone)
{
	lvgl_lock();

	lv_obj_t *screen = begin_page(SAFICHARGE_COLOR_SECONDARY);

	status_create(screen, info);
	error_create_banner(screen);
	error_create_device_card(screen, 0, SAFICHARGE_SYMBOL_MICROCHIP, "Charge controller");
	error_create_device_card(screen, 1, SAFICHARGE_SYMBOL_GAUGE, "Energy meter");
	error_create_device_card(screen, 2, NULL, "BMS");
	error_create_support_panel(screen, support_phone);
	create_serial(screen, info);

	status_apply_online(false);
	status_apply_update(false, 0);
	for (int i = 0; i < ERR_DEVICE_COUNT; i++) {
		error_apply_device(i, true);
	}

	end_page("Error");

	lvgl_unlock();
}

void display_ui_error_update(bool controller_ok, bool meter_ok, bool bms_ok, bool online,
			     bool update_available, uint8_t update_percent)
{
	lvgl_lock();

	if (error_page.cards[0] == NULL) {
		lvgl_unlock();
		return;
	}

	error_apply_device(0, controller_ok);
	error_apply_device(1, meter_ok);
	error_apply_device(2, bms_ok);

	status_apply_online(online);
	status_apply_update(update_available, update_percent);

	lvgl_unlock();
}

/* ------------------------------------------------------------------------- */
/* Firmware update page                                                       */
/* ------------------------------------------------------------------------- */

static void image_rotation_anim_cb(void *var, int32_t value)
{
	lv_image_set_rotation(static_cast<lv_obj_t *>(var), value);
}

/* Dark circle with a yellow sync icon turning clockwise, endlessly. The icon is an
 * A8 image (rotating a label would need an ARGB8888 layer). Deleted with the page.
 */
static lv_obj_t *fw_update_create_spinner(lv_obj_t *parent)
{
	lv_obj_t *circle = create_box(parent, UI_COLOR_INK, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(circle, FWU_ICON_D, FWU_ICON_D);

	lv_obj_t *icon = lv_image_create(circle);
	lv_image_set_src(icon, &saficharge_icon_sync);
	lv_obj_set_style_image_recolor(icon, lv_color_hex(UI_COLOR_YELLOW), LV_PART_MAIN);
	lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_center(icon);

	lv_anim_t anim;
	lv_anim_init(&anim);
	lv_anim_set_var(&anim, icon);
	lv_anim_set_exec_cb(&anim, image_rotation_anim_cb);
	lv_anim_set_values(&anim, 0, 3600); /* 0.1 degree units */
	lv_anim_set_duration(&anim, FWU_SPIN_MS);
	lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
	lv_anim_set_path_cb(&anim, lv_anim_path_linear);
	lv_anim_start(&anim);

	return circle;
}

/* Spinner, then "Firmware update ready" over "The charger will restart to install it.",
 * centred as one group.
 */
static void fw_update_create_title(lv_obj_t *screen)
{
	lv_obj_t *group = create_group(screen);
	lv_obj_align(group, LV_ALIGN_TOP_MID, 0, FWU_TITLE_Y);

	fw_update_create_spinner(group);

	/* Title + subtitle, vertically centred on the circle */
	const int32_t title_h = lv_font_get_line_height(&saficharge_font_text_20);
	const int32_t sub_h = lv_font_get_line_height(LV_FONT_DEFAULT);
	const int32_t text_y = (FWU_ICON_D - title_h - sub_h) / 2;

	lv_obj_t *title = create_label(group, "Firmware update ready", UI_COLOR_INK,
				       &saficharge_font_text_20);
	lv_obj_set_pos(title, FWU_ICON_D + FWU_TITLE_GAP, text_y);

	lv_obj_t *sub = create_label(group, "The charger will restart to install it.",
				     UI_COLOR_TEXT, NULL);
	lv_obj_set_pos(sub, FWU_ICON_D + FWU_TITLE_GAP, text_y + title_h);
}

/* Version card: small spaced caption over the version. CURRENT is white with a dark
 * outline, NEW is dark with a yellow version.
 */
static void fw_update_create_version_card(lv_obj_t *screen, int32_t x, bool is_new,
					  const char *version)
{
	lv_obj_t *card;

	if (is_new) {
		card = create_box(screen, UI_COLOR_INK, LV_OPA_COVER, FWU_CARD_RADIUS);
	} else {
		card = create_outline(screen, UI_COLOR_INK, CARD_BORDER, FWU_CARD_RADIUS);
		lv_obj_set_style_bg_color(card, lv_color_hex(UI_COLOR_WHITE), LV_PART_MAIN);
		lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
	}
	lv_obj_set_size(card, FWU_CARD_W, FWU_CARD_H);
	lv_obj_set_pos(card, x, FWU_CARD_Y);

	/* The dark card has no border: shift its contents to line up with the outlined one */
	const int32_t ofs = is_new ? CARD_BORDER : 0;

	lv_obj_t *caption = create_label(card, is_new ? "NEW" : "CURRENT",
					 is_new ? UI_COLOR_WHITE : UI_COLOR_TEXT,
					 &saficharge_font_small_12);
	lv_obj_set_style_text_letter_space(caption, 2, LV_PART_MAIN);
	if (is_new) {
		lv_obj_set_style_text_opa(caption, LV_OPA_80, LV_PART_MAIN);
	}
	lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, FWU_CARD_CAPTION_Y + ofs);

	lv_obj_t *value = create_label(card, (version && version[0]) ? version : "--",
				       is_new ? UI_COLOR_YELLOW : UI_COLOR_INK,
				       &saficharge_font_version_28);
	lv_obj_align(value, LV_ALIGN_TOP_MID, 0, FWU_CARD_VERSION_Y + ofs);
}

/* "Restarting in N s", the countdown bar and the "do not switch off" note. */
static void fw_update_create_countdown(lv_obj_t *screen)
{
	fw_update.countdown = create_label(screen, "Restarting in --", UI_COLOR_INK,
					   &saficharge_font_text_16);
	lv_label_set_recolor(fw_update.countdown, true);
	lv_obj_align(fw_update.countdown, LV_ALIGN_TOP_MID, 0, FWU_COUNT_Y);

	lv_obj_t *track = create_box(screen, UI_COLOR_BAR_EMPTY, LV_OPA_COVER, LV_RADIUS_CIRCLE);
	lv_obj_set_size(track, FWU_BAR_W, FWU_BAR_H);
	lv_obj_align(track, LV_ALIGN_TOP_MID, 0, FWU_BAR_Y);

	fw_update.bar_fill = create_box(track, SAFICHARGE_COLOR_PRIMARY, LV_OPA_COVER,
					LV_RADIUS_CIRCLE);
	lv_obj_set_size(fw_update.bar_fill, 0, FWU_BAR_H);
	lv_obj_align(fw_update.bar_fill, LV_ALIGN_LEFT_MID, 0, 0);
	fw_update.fill_w = -1;

	lv_obj_t *note = create_label(screen, "Please do not switch off or unplug the charger.",
				      UI_COLOR_TEXT, NULL);
	lv_obj_align(note, LV_ALIGN_TOP_MID, 0, FWU_NOTE_Y);
}

void display_ui_show_firmware_update_page(const display_ui_home_info_t *info,
					  const char *current_version, const char *new_version)
{
	const int32_t left_x = (UI_SCREEN_W - 2 * FWU_CARD_W - FWU_CARD_GAP) / 2;

	lvgl_lock();

	lv_obj_t *screen = begin_page(SAFICHARGE_COLOR_SECONDARY);

	status_create(screen, info);
	fw_update_create_title(screen);
	fw_update_create_version_card(screen, left_x, false, current_version);
	fw_update_create_version_card(screen, left_x + FWU_CARD_W + FWU_CARD_GAP, true, new_version);

	lv_obj_t *arrow = create_label(screen, SAFICHARGE_SYMBOL_ARROW_RIGHT,
				       SAFICHARGE_COLOR_PRIMARY, &saficharge_font_icon_22);
	lv_obj_align(arrow, LV_ALIGN_TOP_MID, 0,
		     FWU_CARD_Y + (FWU_CARD_H - lv_font_get_line_height(&saficharge_font_icon_22)) / 2);

	fw_update_create_countdown(screen);
	create_serial(screen, info);

	status_apply_online(false);
	status_apply_update(false, 0);

	end_page("Firmware update");

	lvgl_unlock();
}

void display_ui_firmware_update_update(uint32_t remaining_ms, uint32_t total_ms, bool online,
				       bool update_available, uint8_t update_percent)
{
	if (remaining_ms > total_ms) {
		remaining_ms = total_ms;
	}

	/* Round up: "1 s" until the very end, never "0 s" while time is left */
	const uint32_t seconds = (uint32_t)(((uint64_t)remaining_ms + 999U) / 1000U);
	const int32_t fill_w = (total_ms == 0U)
		? FWU_BAR_W
		: (int32_t)((uint64_t)(total_ms - remaining_ms) * FWU_BAR_W / total_ms);
	char text[48];

	/* Number in brand orange via label recolour: "#RRGGBB text#" */
	snprintk(text, sizeof(text), "Restarting in #%06X %u# s", SAFICHARGE_COLOR_PRIMARY,
		 (unsigned int)seconds);

	lvgl_lock();

	if (fw_update.countdown == NULL) {
		lvgl_unlock();
		return;
	}

	label_update(fw_update.countdown, text);

	if (fill_w != fw_update.fill_w) {
		fw_update.fill_w = fill_w;
		lv_obj_set_width(fw_update.bar_fill, fill_w);
	}

	status_apply_online(online);
	status_apply_update(update_available, update_percent);

	lvgl_unlock();
}
