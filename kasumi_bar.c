#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <cairo.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <gio/gio.h>
#include <gio/gdesktopappinfo.h>
#include <gio/gunixinputstream.h>
#include <glib-unix.h>
#include <gtk/gtk.h>
#include <libgen.h>
#include <librsvg/rsvg.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <math.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define MAX_WORKSPACES 9
#define PILL_H 28
#define WS_PILL_H 28.0
#define WS_PAD_X 3.5
#define WS_SEG_W 35.0
#define WS_GLOW_PAD_X 4.0
#define WS_GLOW_PAD_Y 1.0
#define WS_AREA_H ((int)(WS_PILL_H + WS_GLOW_PAD_Y * 2.0))
#define WS_GLIDE_US 500000
#define WS_HOVER_US 320000

#define MAX_OUT_MODES 64
#define DISP_MIN_W 800
#define DISP_MAX_W 3840
#define DISP_MIN_H 600
#define DISP_MAX_H 2160
#define DISP_MIN_HZ 30
#define DISP_MAX_HZ 240

enum island_page {
	ISLAND_NONE = 0,
	ISLAND_LAUNCHER,
	ISLAND_NETWORK,
	ISLAND_BLUETOOTH,
	ISLAND_AUDIO,
	ISLAND_MEDIA,
	ISLAND_CLOCK,
	ISLAND_POWER,
	ISLAND_HOME,
	ISLAND_WALLPAPER,
	ISLAND_WINDOWS,
	ISLAND_SINGLE_HUB,
};

enum anim_phase {
	ANIM_HIDDEN = 0,
	ANIM_OPENING,
	ANIM_OPEN,
	ANIM_CLOSING,
};

struct out_mode_entry {
	int w, h, mhz;
};

struct m3_palette {
	double surface[3];
	double surface_container[3];
	double surface_container_high[3];
	double surface_container_highest[3];
	double primary[3];
	double on_primary[3];
	double primary_container[3];
	double on_primary_container[3];
	double secondary_container[3];
	double tertiary[3];
	double on_surface[3];
	double on_surface_variant[3];
};

enum icon_color_role {
	ICON_ON_SURFACE = 0,
	ICON_ON_SURFACE_VAR,
	ICON_ON_PRIMARY,
	ICON_ON_PRIMARY_CONT,
	ICON_PRIMARY,
	ICON_ERR,
	ICON_ARCH,
	ICON_MEDIA_BAR,
	ICON_MEDIA_PLAY,
	ICON_VOL_BAR,
	ICON_VOL_MUTE,
	ICON_MOON,
	ICON_DOCK_DRAWER,
	ICON_SUN,
	ICON_BAR_FG,
	ICON_DARK_CHIP,
};

struct bar_app {
	GtkApplication *gtk_app;
	GtkWidget *bar_win;
	GtkWidget *bar_root;
	GtkCssProvider *css_provider;
	bool is_light_theme;
	bool theme_scheme_initialized;
	bool last_applied_light_theme;
	double theme_light_blend;
	double theme_light_blend_from;
	double seed_r, seed_g, seed_b;
	struct m3_palette m3;
	struct m3_palette m3_from;
	struct m3_palette m3_to;
	gint64 theme_anim_start_us;
	guint theme_tick_id;
	int theme_icon_step;
	bool bar_glass;
	int bar_glass_radius;
	double bar_glass_alpha;
	double bar_glass_blur;
	GtkWidget *bar_glass_r_lbl;
	GtkWidget *bar_glass_a_lbl;
	GtkWidget *bar_glass_b_lbl;
	GtkWidget *bar_glass_row;
	GtkWidget *bar_glass_r_row;
	GtkWidget *bar_glass_a_row;
	GtkWidget *bar_glass_b_row;
	/* Bottom Google-style / macOS Liquid Glass Dock */
	bool dock_enabled;
	int dock_style; /* 0 = default full-width, 1 = macOS liquid glass */
	int bar_style;  /* 0 = default, 1 = single dynamic island, 2 = segmented pills */
	int dock_glass_radius;
	double dock_glass_alpha;
	double dock_glass_blur;
	GtkWidget *dock_glass_r_lbl;
	GtkWidget *dock_glass_a_lbl;
	GtkWidget *dock_glass_b_lbl;
	GtkWidget *home_back_btn;
	GtkWidget *dock_win;
	GtkWidget *dock_fixed;
	GtkWidget *dock_shell;
	GtkWidget *dock_bar;
	GtkWidget *dock_drawer_btn;
	GtkWidget *dock_pins_box;
	GtkWidget *dock_drawer_card;
	GtkWidget *dock_drawer_entry;
	GtkWidget *dock_drawer_flow;
	GtkWidget *dock_drawer_scroll;
	GtkWidget *dock_tip_card;
	GtkWidget *dock_tip_lbl;
	GtkWidget *dock_ctx_pop;
	GtkWidget *dock_pin_cnt_lbl;
	GtkWidget *disp_cur_lbl;
	bool dock_drawer_open;
	bool dock_drag_over;
	double dd_x, dd_y, dd_w, dd_h, dd_r, dd_alpha;
	double dd_vx, dd_vy, dd_vw, dd_vh;
	double dd_tx, dd_ty, dd_tw, dd_th, dd_tr;
	double dd_cw, dd_ch;
	double dd_genie_p;
	double dd_anchor_x, dd_anchor_y, dd_anchor_w;
	gint64 dock_drw_last_us;
	guint dock_drw_tick_id;
	GtkWidget *dock_drw_fade;
	GtkWidget *dock_drop_bar;
	int dock_drop_idx;
	GtkDragSource *active_dock_drag_src;
	int dock_bar_x, dock_bar_y, dock_bar_w, dock_bar_h;
	int dock_drw_x, dock_drw_y, dock_drw_w, dock_drw_h;
	GPtrArray *dock_pins;
	char *dock_ctx_app_id;
	char *dock_ctx_win_id;
	GtkWidget *vec_icons[64];
	int num_vec_icons;

	/* Left group */
	GtkWidget *arch_btn;
	GtkWidget *arch_img;
	bool arch_hovered;
	GtkWidget *wp_btn;
	GtkWidget *wp_img;
	GtkWidget *bt_btn;
	GtkWidget *bt_img;
	GtkWidget *media_btn;
	GtkWidget *media_img;
	GtkWidget *media_lbl;

	/* Center group */
	GtkWidget *clock_btn;
	GtkWidget *ws_area;

	/* Right group */
	GtkWidget *wifi_btn;
	GtkWidget *wifi_img;
	GtkWidget *wifi_lbl;
	GtkWidget *vol_btn;
	GtkWidget *vol_lbl;
	GtkWidget *vol_img;
	GtkWidget *bat_btn;
	GtkWidget *bat_img;
	GtkWidget *bat_lbl;
	GtkWidget *ctrl_btn;
	GtkWidget *ctrl_img;
	GtkWidget *draw_top_btn;
	GtkWidget *draw_top_img;
	GtkWidget *power_btn;
	GtkWidget *pwr_img;

	/* Unified Dynamic Island overlay */
	GtkWidget *island_win;
	GtkWidget *island_fixed;
	GtkWidget *island_bg_area;
	GtkWidget *island_card;
	GtkWidget *island_stack;
	enum island_page island_page;
	enum anim_phase island_phase;
	double isl_x, isl_y, isl_w, isl_h, isl_r, isl_alpha;
	double isl_tx, isl_ty, isl_tw, isl_th, isl_tr;
	double isl_cw, isl_ch;
	double isl_vx, isl_vy, isl_vw, isl_vh;
	double isl_anchor_cx;
	gint64 isl_last_us;
	guint isl_tick_id;

	/* Launcher */
	GtkWidget *search_entry;
	GtkWidget *running_scroll;
	GtkWidget *running_box;
	GtkWidget *flow_box;
	const char *cat_filter;
	/* Wallpaper Picker */
	GtkWidget *wp_search_entry;
	GtkWidget *wp_flow_box;
	GtkWidget *wp_up_btn;
	char *wp_active_path;
	char *wp_dir;
	guint wp_load_gen;
	bool wp_loaded;
	GtkWidget *cat_btns[4];
	int prewarm_idx;
	guint prewarm_id;

	/* Network & Bluetooth */
	GtkWidget *conn_seg_wifi;
	GtkWidget *conn_seg_bt;
	GtkWidget *conn_sub_stack;
	GtkWidget *net_status_lbl;
	GtkWidget *net_detail_lbl;
	GtkWidget *net_wifi_detail_lbl;
	GtkWidget *net_wifi_sw;
	GtkWidget *net_wifi_list;
	GtkWidget *net_wifi_status_lbl;
	GtkWidget *net_wifi_pw_box;
	GtkWidget *net_wifi_pw_title;
	GtkWidget *net_wifi_pw_entry;
	GtkWidget *net_wifi_pw_btn;
	char wifi_pending_ssid[128];
	bool wifi_conn_busy;
	bool net_sw_updating;
	GtkWidget *bt_detail_lbl;
	GtkWidget *bt_status_lbl;
	GtkWidget *bt_sw;
	GtkWidget *bt_list;
	bool bt_sw_updating;
	bool bt_action_busy;

	/* Audio */
	GtkWidget *audio_pct_lbl;
	GtkWidget *audio_mute_btn;
	GtkWidget *audio_mute_img;
	GtkWidget *audio_mic_btn;
	GtkWidget *audio_scale;
	GtkWidget *audio_sinks_box;
	bool audio_scale_updating;
	int cur_vol_pct;
	bool cur_vol_muted;

#define EQ_BANDS 15
#define EQ_BARS 29

	/* Media */
	GtkWidget *media_title_lbl;
	GtkWidget *media_sub_lbl;
	GtkWidget *media_cover_bar;
	GtkWidget *media_cover_isl;
	GtkWidget *media_disc_isl;
	GdkTexture *media_art_tex;
	char media_art_url[512];
	char media_artist_str[128];

	/* Control Center Home & Telemetry History */
	GtkWidget *home_user_lbl;
	GtkWidget *home_uptime_lbl;
	GtkWidget *home_cpu_lbl;
	GtkWidget *home_ram_lbl;
	GtkWidget *home_chart_area;
	double cpu_hist[36];
	double ram_hist[36];
	int hist_count;

	/* Left-edge Slide-out Drawing Pad */
	GtkWidget *draw_win;
	GtkWidget *draw_fixed;
	GtkWidget *draw_card;
	GtkWidget *draw_stack;
	GtkWidget *draw_apps_flow;
	GtkWidget *hotkeys_win;
	GtkWidget *hotkeys_fixed;
	GtkWidget *hotkeys_card;
	bool hotkeys_open;
	GtkWidget *draw_canvas;
	GtkWidget *draw_size_lbl;
	GtkWidget *draw_size_pop;
	GtkWidget *draw_color_pop;
	GtkWidget *draw_sv_area;
	GtkWidget *draw_hue_area;
	GtkWidget *draw_color_dot;
	double draw_hue, draw_sat, draw_val;
	bool draw_open;
	double draw_x, draw_y, draw_w, draw_h;
	double draw_tx, draw_ty, draw_tw, draw_th;
	double draw_vx, draw_vy, draw_vw, draw_vh;
	double draw_anchor_y;
	double draw_tab_drag_y0;
	bool draw_tab_dragged;
	bool draw_tab_dragging;
	guint draw_tick_id;
	gint64 draw_last_us;
	GArray *draw_strokes;
	int draw_cur_stroke;
	double draw_color[3];
	double draw_brush_w;
	bool draw_eraser;
	GtkWidget *media_play_img;
	GtkWidget *media_eq_area;
	GtkWidget *media_eq_bar;
	guint media_bar_eq_tick;
	gint64 media_bar_last_us;
	double eq_phase;
	double vinyl_angle;
	double tonearm_t;
	int vinyl_hover;
	int vinyl_pressed;
	double vinyl_btn_x[3];
	double vinyl_btn_y;
	double vinyl_btn_r;
	guint eq_tick_id;
	GSubprocess *eq_proc;
	int eq_fd;
	guint eq_fd_src;
	char eq_line_buf[512];
	int eq_line_len;
	double eq_bars[EQ_BARS];
	double eq_target[EQ_BARS];
	bool eq_has_audio;
	gint64 eq_last_us;

	/* Clock & System Telemetry */
	GtkWidget *clock_hero_lbl;
	GtkWidget *clock_date_lbl;
	GtkWidget *clock_sub_stack;
	GtkWidget *clock_tank_area;
	bool clock_cal_view;
	int cal_year;
	int cal_month;
	double tank_phase;
	guint tank_tick_id;
	gint64 tank_last_us;
	double cpu_pct;
	double ram_gb;
	double ram_pct;
	double temp_c;
	bool has_temp;
	uint64_t prev_cpu_total;
	uint64_t prev_cpu_idle;

	/* Win11-style Clean Desktop Right-Click Menu */
	GtkWidget *menu_win;
	GtkWidget *menu_fixed;
	GtkWidget *menu_bg_area;
	GtkWidget *menu_card;
	GtkWidget *menu_stack;
	enum anim_phase menu_phase;
	double menu_x, menu_y, menu_w, menu_h, menu_alpha, menu_scale;
	double menu_tx, menu_ty, menu_tw, menu_th;
	double menu_vw, menu_vh, menu_vscale;
	gint64 menu_last_us;
	guint menu_tick_id;

	GtkWidget *menu_out_badge;
	GtkWidget *menu_w_spin;
	GtkWidget *menu_h_spin;
	GtkWidget *menu_hz_spin;
	GtkWidget *menu_moon_btn;
	GtkWidget *menu_sun_btn;
	GtkWidget *menu_moon_img;
	GtkWidget *menu_sun_img;

	/* Output state */
	char out_name[64];
	int out_w, out_h, out_mhz;
	struct out_mode_entry out_modes[MAX_OUT_MODES];
	int num_out_modes;
	struct out_mode_entry pending_modes[MAX_OUT_MODES];
	int num_pending_modes;

	/* Cached Rsvg handles & workspace Cairo surfaces */
	RsvgHandle *h_arch;
	RsvgHandle *h_bt;
	RsvgHandle *h_wifi;
	RsvgHandle *h_bat;
	RsvgHandle *h_search;
	RsvgHandle *h_hp;
	RsvgHandle *h_power;
	RsvgHandle *h_play;
	RsvgHandle *h_pause;
	RsvgHandle *h_vol;
	RsvgHandle *h_mute;
	RsvgHandle *h_moon;
	RsvgHandle *h_sun;
	cairo_surface_t *surf_ws_inactive[MAX_WORKSPACES];
	cairo_surface_t *surf_ws_active[MAX_WORKSPACES];
	int surf_ws_w[MAX_WORKSPACES];
	int surf_ws_h[MAX_WORKSPACES];

	/* Glass-glider workspace animation (cc.html timing) */
	int num_workspaces;
	int active_ws;
	int occupied_mask;
	int hover_ws;
	bool ws_pill_hovered;
	double ws_hover_t;
	double glider_x;
	double glider_from_x;
	double glider_prog;
	gint64 glider_start_us;
	gint64 ws_last_tick_us;
	guint ws_tick_id;

	bool bt_connected;
	bool media_playing;
	bool clock_detailed;
	bool async_busy;
	bool detail_busy;

	char assets_dir[1024];
	char media_track_str[256];

	/* IPC */
	int ipc_fd;
	GIOChannel *ipc_chan;
	GString *ipc_buf;
	bool collecting_wins;
	GPtrArray *pending_wins;
	char *last_wins_sig;
	/* --- V2 Upgrades: Bar/Dock styles, Single Island Hub, Radial Net/BT, Usage, Widgets --- */
	GtkWidget *bar_left_box;
	GtkWidget *bar_center_box;
	GtkWidget *bar_right_box;
	GtkWidget *notch_wrap;
	GtkWidget *notch_btn;
	GtkWidget *notch_lbl;
	GtkWidget *notch_glow_area;
	bool notch_hovered;
	double notch_glow_alpha;
	double notch_glow_phase;
	guint notch_glow_tick;
	GtkWidget *s2_media_pill;
	GtkWidget *s2_media_cover;
	GtkWidget *s2_media_lbl;
	GtkWidget *s2_media_sub_lbl;
	GtkWidget *s2_media_play_btn;
	GtkWidget *s2_center_btn;
	GtkWidget *s2_time_lbl;
	GtkWidget *s2_date_lbl;
	GtkWidget *s2_weather_lbl;
	GtkWidget *s2_bt_btn;
	GtkWidget *s2_bt_img;
	GtkWidget *s2_bt_lbl;
	GtkWidget *s2_widgets_btn;
	GtkWidget *s2_win_btn;
	GtkWidget *s2_left_group;
	GtkWidget *s2_right_group;
	GtkWidget *s2_status_group;
	GtkWidget *s2_pwr_btn;
	GtkWidget *dock_style_btns[2];
	GtkWidget *bar_style_btns[3];

	/* Single Dynamic Island Hub */
	GtkWidget *hub_stack;
	GtkWidget *hub_tab_btns[4];
	GtkWidget *hub_global_tabs;
	GtkWidget *hub_g_tab_btns[4];
	GtkWidget *hub_g_conn_btn;
	GtkWidget *hub_g_vol_btn;
	GtkWidget *hub_g_win_btn;
	GtkWidget *hub_g_wp_btn;
	GtkWidget *hub_g_set_btn;
	GtkWidget *hub_g_pwr_btn;
	GtkWidget *hub_inner_tabs_row;
	int hub_active_tab;
	GtkWidget *hub_dash_area;
	GtkWidget *hub_media_area;
	GtkWidget *hub_perf_area;
	GtkWidget *hub_weather_area;
	GtkWidget *hub_source_lbl;
	guint hub_anim_tick;
	guint conn_wifi_tick_id;
	guint conn_bt_tick_id;
	double hub_wave_phase;
	struct {
		double angle;
		double vel;
		double drag_start_x;
		double drag_start_y;
		double drag_last_ang;
		gint64 drag_last_us;
		bool dragging;
		guint inertia_tick_id;
		gint64 last_tick_us;
	} clk_orbit, wifi_orbit, bt_orbit;
	double media_pos_sec;
	double media_len_sec;
	char media_player_name[64];
	gint64 media_act_grace_us;
	char media_album_str[128];

	/* Extended Telemetry */
	char cpu_model[96];
	char gpu_name[96];
	double gpu_pct;
	double gpu_temp;
	bool has_gpu;
	double ram_total_gb;
	double disk_used_gb;
	double disk_total_gb;
	double disk_pct;
	uint64_t prev_net_rx;
	uint64_t prev_net_tx;
	gint64 prev_net_us;
	double net_rx_kbs;
	double net_tx_kbs;
	double net_rx_hist[32];
	double net_total_rx_gb;
	double net_total_tx_gb;
	long uptime_sec;

	/* Weather Cache */
	bool weather_loaded;
	bool weather_fetching;
	gint64 weather_last_us;
	int weather_temp_c;
	int weather_feels_c;
	int weather_humid;
	int weather_wind_kmh;
	int weather_rain_pct;
	char weather_desc[64];
	char weather_city[64];
	int weather_hourly_t[8];
	char weather_hourly_lbl[8][12];

	/* Radial Connect Hub (WiFi + BT) */
	bool conn_wifi_list_mode;
	bool conn_bt_list_mode;
	GtkWidget *conn_wifi_mode_stack;
	GtkWidget *conn_bt_mode_stack;
	GtkWidget *conn_wifi_hub_area;
	GtkWidget *conn_bt_hub_area;
	GtkWidget *conn_pwr_btn;
	char wifi_ssid_cur[128];
	char wifi_band[48];
	char wifi_ip[48];
	char wifi_sec[48];
	int wifi_sig;
	char bt_dev_cur[128];
	char bt_mac[48];
	char bt_bat_str[32];
	char bt_profile[48];

	/* App Usage / System Process Hub */
	struct usage_rec {
		char app_id[64];
		int secs;
	} usage_entries[64];
	int num_usage_entries;
	char usage_last_app[64];
	time_t usage_last_ts;
	int usage_day_secs[7]; /* Mon..Sun */
	GtkWidget *win_hub_stack;
	GtkWidget *win_tab_btns[2];
	GtkWidget *usage_chart_area;
	GtkWidget *usage_list_box;
	GtkWidget *usage_today_lbl;
	GtkWidget *usage_avg_lbl;

	/* Upgraded Visual Display Settings */
	GtkWidget *disp_preview_area;
	GtkWidget *disp_preset_grid;
	GtkWidget *disp_preset_btns[16];
	int disp_mode_w[16];
	int disp_mode_h[16];
	int disp_num_unique;
	int disp_built_src_count;
	GtkWidget *disp_hz_scale;
	GtkWidget *disp_hz_lbl;
	int disp_sel_w;
	int disp_sel_h;
	int disp_sel_hz;
	bool disp_updating;

	/* Desktop Widgets & Grid Editor */
	bool widgets_snap;
	int widgets_grid;
	bool widgets_edit_mode;
	GtkWidget *widget_win;
	GtkWidget *widget_fixed;
	GtkWidget *widget_grid_area;
	GtkWidget *widget_toolbar;
	GtkWidget *widget_type_dd;
	GtkWidget *widget_grid_dd;
	GtkWidget *widget_snap_btn;
	GPtrArray *widgets; /* struct desk_widget* */
	int widget_sel_idx;
	bool widget_dragging;
	int widget_drag_idx;
	double widget_drag_ox;
	double widget_drag_oy;
	double widget_drag_sx;
	double widget_drag_sy;
	GtkWidget *widget_edit_btn_settings;
};

struct win_entry {
	char *id;
	bool focused;
	int ws;
	char *app_id;
	char *title;
};

struct launcher_item {
	GAppInfo *app;
	char *search_haystack;
	char *cats_lower;
};

/* --- Crisp Rounded Vector Symbols --- */

static const char *SVG_PLAY =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<path fill='#000' d='M8 5.5v13l10-6.5L8 5.5z'/></svg>";

static const char *SVG_PAUSE =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<rect fill='#000' x='6' y='5' width='4.2' height='14' rx='1.5'/>"
	"<rect fill='#000' x='13.8' y='5' width='4.2' height='14' rx='1.5'/></svg>";

static const char *SVG_PREV __attribute__((unused)) =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<rect fill='#000' x='5.5' y='6' width='2.4' height='12' rx='1.2'/>"
	"<path fill='#000' d='M18.5 6.5v11L9.5 12l9-5.5z'/></svg>";

static const char *SVG_NEXT __attribute__((unused)) =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<rect fill='#000' x='16.1' y='6' width='2.4' height='12' rx='1.2'/>"
	"<path fill='#000' d='M5.5 6.5v11l9-5.5-9-5.5z'/></svg>";

static const char *SVG_HEADPHONES =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M3 14h3a2 2 0 0 1 2 2v3a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-7a9 9 0 0 1 18 0v7"
	"a2 2 0 0 1-2 2h-1a2 2 0 0 1-2-2v-3a2 2 0 0 1 2-2h3'/></svg>";

static const char *SVG_POWER =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.1' stroke-linecap='round'>"
	"<path d='M12 3v9'/><path d='M18.36 6.64a9 9 0 1 1-12.73 0'/></svg>";

static const char *SVG_REFRESH =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M21 12a9 9 0 1 1-2.64-6.36'/><polyline points='21 3 21 9 15 9'/></svg>";

static const char *SVG_DISPLAY =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='3' y='4' width='18' height='12' rx='2.2'/>"
	"<path d='M8 20h8M12 16v4'/></svg>";

static const char *SVG_WALLPAPER =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='3' y='4' width='18' height='16' rx='2.5'/>"
	"<circle cx='8.5' cy='9.5' r='1.5'/>"
	"<path d='M21 15l-4.5-4.5L7 20'/></svg>";

static const char *SVG_TERMINAL =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='3' y='4' width='18' height='16' rx='2.5'/>"
	"<polyline points='8 10 11 12.5 8 15'/><line x1='13' y1='15' x2='16.5' y2='15'/></svg>";

static const char *SVG_CONTROL_CENTER =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<rect x='2.5' y='3.6' width='19' height='7.4' rx='3.7' fill='none' stroke='#000' stroke-width='2.0'/>"
	"<circle cx='17.6' cy='7.3' r='2.2' fill='#000'/>"
	"<path fill='#000' fill-rule='evenodd' d='M6.2 13 H17.8 A3.7 3.7 0 0 1 21.5 16.7 A3.7 3.7 0 0 1 17.8 20.4 H6.2 A3.7 3.7 0 0 1 2.5 16.7 A3.7 3.7 0 0 1 6.2 13 Z M6.3 14.5 A2.2 2.2 0 1 0 6.3 18.9 A2.2 2.2 0 1 0 6.3 14.5 Z'/>"
	"</svg>";

static const char *SVG_BT_BOLD =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.35' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M6.8 7.5 L17.2 16.8 L12 21.2 V2.8 L17.2 7.2 L6.8 16.5'/>"
	"</svg>";

static const char *SVG_WIFI_BOLD =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.55' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M2.8 8.8 C8.2 3.8 15.8 3.8 21.2 8.8'/>"
	"<path d='M6.2 12.6 C9.6 9.4 14.4 9.4 17.8 12.6'/>"
	"<path d='M9.6 16.2 C11.0 14.9 13.0 14.9 14.4 16.2'/>"
	"<circle cx='12' cy='19.3' r='1.9' fill='#000' stroke='none'/>"
	"</svg>";

static const char *SVG_HP_BOLD =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<path d='M4.2 13.6 V12 A7.8 7.8 0 0 1 19.8 12 V13.6' fill='none' stroke='#000' stroke-width='2.5' stroke-linecap='round'/>"
	"<rect x='3.0' y='12.5' width='4.8' height='7.6' rx='2.2' fill='#000'/>"
	"<rect x='16.2' y='12.5' width='4.8' height='7.6' rx='2.2' fill='#000'/>"
	"</svg>";

static const char *SVG_PWR_BOLD =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.45' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M12 3.2 V11.4'/>"
	"<path d='M7.2 6.0 A7.8 7.8 0 1 0 16.8 6.0'/>"
	"</svg>";

static const char *SVG_DRAW_BOLD =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.25' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='3.2' y='4.2' width='17.6' height='15.6' rx='3.2'/>"
	"<line x1='9.2' y1='4.6' x2='9.2' y2='19.4'/>"
	"</svg>";

static const char *SVG_WP_BOLD =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.0' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='6.5' y='3.2' width='14.2' height='12.8' rx='2.4'/>"
	"<circle cx='11.0' cy='7.4' r='1.35' fill='#000' stroke='none'/>"
	"<path d='M7.2 13.8 L11.4 10.0 L14.6 12.8 L17.0 10.8 L20.2 13.8'/>"
	"<path d='M3.4 8.2 V17.8 A2.4 2.4 0 0 0 5.8 20.2 H15.8'/>"
	"</svg>";

static const char *SVG_DOCK_DRAWER =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<rect x='3.0' y='3.0' width='6.8' height='6.8' rx='2.4' fill='#000'/>"
	"<rect x='14.2' y='3.0' width='6.8' height='6.8' rx='2.4' fill='#000'/>"
	"<rect x='3.0' y='14.2' width='6.8' height='6.8' rx='2.4' fill='#000'/>"
	"<circle cx='16.7' cy='16.7' r='2.9' fill='none' stroke='#000' stroke-width='2.1'/>"
	"<path d='M18.9 18.9L21.4 21.4' fill='none' stroke='#000' stroke-width='2.1' stroke-linecap='round'/>"
	"</svg>";

static const char *SVG_APPS =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<rect fill='#000' x='4' y='4' width='6.5' height='6.5' rx='2'/>"
	"<rect fill='#000' x='13.5' y='4' width='6.5' height='6.5' rx='2'/>"
	"<rect fill='#000' x='4' y='13.5' width='6.5' height='6.5' rx='2'/>"
	"<rect fill='#000' x='13.5' y='13.5' width='6.5' height='6.5' rx='2'/></svg>";

static const char *SVG_CHEVRON_R =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.1' stroke-linecap='round' stroke-linejoin='round'>"
	"<polyline points='9 6 15 12 9 18'/></svg>";

static const char *SVG_CHEVRON_L =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.1' stroke-linecap='round' stroke-linejoin='round'>"
	"<polyline points='15 6 9 12 15 18'/></svg>";

static const char *SVG_VOL =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<polygon points='11 5 6 9 2 9 2 15 6 15 11 19 11 5' fill='#000'/>"
	"<path d='M15.5 8.5a5 5 0 0 1 0 7'/><path d='M18.5 6a8.5 8.5 0 0 1 0 12'/></svg>";

static const char *SVG_MUTE =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<polygon points='11 5 6 9 2 9 2 15 6 15 11 19 11 5' fill='#000'/>"
	"<line x1='22' y1='9' x2='16' y2='15'/><line x1='16' y1='9' x2='22' y2='15'/></svg>";

static const char *SVG_MIC =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='9' y='3' width='6' height='11' rx='3'/>"
	"<path d='M5 11a7 7 0 0 0 14 0'/><line x1='12' y1='18' x2='12' y2='21'/></svg>";

static const char *SVG_CAL __attribute__((unused)) =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='3' y='5' width='18' height='16' rx='2.5'/>"
	"<line x1='3' y1='10' x2='21' y2='10'/>"
	"<line x1='8' y1='3' x2='8' y2='6'/><line x1='16' y1='3' x2='16' y2='6'/></svg>";

static const char *SVG_MUSIC __attribute__((unused)) =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M9 18V6l11-2v12'/><circle cx='6' cy='18' r='3'/><circle cx='17' cy='16' r='3'/></svg>";

static const char *SVG_MOON =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
	"<path fill='#000' d='M20.8 13.6A8.6 8.6 0 0 1 10.4 3.2a8.8 8.8 0 1 0 10.4 10.4z'/></svg>";

static const char *SVG_SUN =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'>"
	"<circle cx='12' cy='12' r='4' fill='#000'/>"
	"<path d='M12 2.4v2.3M12 19.3v2.3M5.1 5.1l1.7 1.7M17.2 17.2l1.7 1.7"
	"M2.4 12h2.3M19.3 12h2.3M5.1 18.9l1.7-1.7M17.2 6.8l1.7-1.7'/></svg>";

static const char *SVG_CHECK =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='2.4' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M5 12.5l4.5 4.5L19 7.5'/></svg>";

static const char *SVG_FOLDER =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='#000'>"
	"<path d='M3 6a2 2 0 0 1 2-2h4.6a2 2 0 0 1 1.6.8l1.2 1.6H19a2 2 0 0 1 2 2v9.6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V6z'/></svg>";

static double clamp_d(double v, double lo, double hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

static double lerp_d(double a, double b, double t) {
	return a + (b - a) * t;
}

static void hsl_to_rgb(double h_deg, double s, double l, double out[3]) {
	double h = fmod(h_deg, 360.0);
	if (h < 0.0) h += 360.0;
	double c = (1.0 - fabs(2.0 * l - 1.0)) * s;
	double x = c * (1.0 - fabs(fmod(h / 60.0, 2.0) - 1.0));
	double m = l - c * 0.5;
	double r = 0, g = 0, b = 0;
	if (h < 60.0) { r = c; g = x; }
	else if (h < 120.0) { r = x; g = c; }
	else if (h < 180.0) { g = c; b = x; }
	else if (h < 240.0) { g = x; b = c; }
	else if (h < 300.0) { r = x; b = c; }
	else { r = c; b = x; }
	out[0] = clamp_d(r + m, 0.0, 1.0);
	out[1] = clamp_d(g + m, 0.0, 1.0);
	out[2] = clamp_d(b + m, 0.0, 1.0);
}

static double rgb_to_hue(double r, double g, double b) {
	double mx = fmax(r, fmax(g, b));
	double mn = fmin(r, fmin(g, b));
	double d = mx - mn;
	if (d < 0.03) return 262.0; /* Ignore JPEG noise on monochrome/gray wallpapers */
	double h = 0.0;
	if (mx == r) h = fmod((g - b) / d + 6.0, 6.0);
	else if (mx == g) h = (b - r) / d + 2.0;
	else h = (r - g) / d + 4.0;
	return h * 60.0;
}

static double rgb_chroma_scale(double r, double g, double b) {
	double mx = fmax(r, fmax(g, b));
	double mn = fmin(r, fmin(g, b));
	double d = mx - mn;
	double sat = (mx > 1e-5) ? (d / mx) : 0.0;
	/* Smoothly desaturate near-gray/monochrome seeds so they stay neutral instead of pink/yellow */
	double t = clamp_d((sat - 0.04) / 0.18, 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}

static void compute_m3_palette(struct m3_palette *p, double sr, double sg, double sb,
		bool is_light) {
	double hue = rgb_to_hue(sr, sg, sb);
	double sc = rgb_chroma_scale(sr, sg, sb);
	if (is_light) {
		hsl_to_rgb(hue, 0.22 * sc, 0.97, p->surface);
		hsl_to_rgb(hue, 0.24 * sc, 0.94, p->surface_container);
		hsl_to_rgb(hue, 0.24 * sc, 0.90, p->surface_container_high);
		hsl_to_rgb(hue, 0.22 * sc, 0.85, p->surface_container_highest);
		hsl_to_rgb(hue, 0.58 * sc, 0.43, p->primary);
		p->on_primary[0] = 1.0; p->on_primary[1] = 1.0; p->on_primary[2] = 1.0;
		hsl_to_rgb(hue, 0.68 * sc, 0.88, p->primary_container);
		hsl_to_rgb(hue, 0.55 * sc, 0.16, p->on_primary_container);
		hsl_to_rgb(hue, 0.30 * sc, 0.87, p->secondary_container);
		hsl_to_rgb(fmod(hue + 32.0, 360.0), 0.52 * sc, 0.44, p->tertiary);
		hsl_to_rgb(hue, 0.14 * sc, 0.13, p->on_surface);
		hsl_to_rgb(hue, 0.12 * sc, 0.36, p->on_surface_variant);
	} else {
		hsl_to_rgb(hue, 0.14 * sc, 0.09, p->surface);
		hsl_to_rgb(hue, 0.16 * sc, 0.13, p->surface_container);
		hsl_to_rgb(hue, 0.17 * sc, 0.18, p->surface_container_high);
		hsl_to_rgb(hue, 0.15 * sc, 0.24, p->surface_container_highest);
		hsl_to_rgb(hue, 0.72 * sc, 0.79, p->primary);
		hsl_to_rgb(hue, 0.52 * sc, 0.16, p->on_primary);
		hsl_to_rgb(hue, 0.42 * sc, 0.27, p->primary_container);
		hsl_to_rgb(hue, 0.76 * sc, 0.89, p->on_primary_container);
		hsl_to_rgb(hue, 0.24 * sc, 0.25, p->secondary_container);
		hsl_to_rgb(fmod(hue + 32.0, 360.0), 0.58 * sc, 0.78, p->tertiary);
		hsl_to_rgb(hue, 0.12 * sc, 0.91, p->on_surface);
		hsl_to_rgb(hue, 0.13 * sc, 0.68, p->on_surface_variant);
	}
}

static void rgb_css(char *buf, size_t cap, const double c[3], double alpha) {
	int r = (int)lround(c[0] * 255.0);
	int g = (int)lround(c[1] * 255.0);
	int b = (int)lround(c[2] * 255.0);
	if (alpha >= 0.999) {
		snprintf(buf, cap, "#%02x%02x%02x", r, g, b);
	} else {
		snprintf(buf, cap, "rgba(%d, %d, %d, %.3f)", r, g, b, alpha);
	}
}

static cairo_surface_t *render_text_to_surface(const char *txt,
		int logical_w, int logical_h, double r, double g, double b);

static void rebuild_ws_surfaces(struct bar_app *app) {
	static const double light_fg[3] = { 0.96, 0.97, 0.98 };
	(void)light_fg;
	const double *inact = app->m3.on_surface_variant;
	const double *act = app->m3.on_primary;

	for (int i = 0; i < MAX_WORKSPACES; i++) {
		if (app->surf_ws_inactive[i]) cairo_surface_destroy(app->surf_ws_inactive[i]);
		if (app->surf_ws_active[i]) cairo_surface_destroy(app->surf_ws_active[i]);
		app->surf_ws_inactive[i] = NULL;
		app->surf_ws_active[i] = NULL;

		char lbl[4];
		snprintf(lbl, sizeof(lbl), "%d", i + 1);
		app->surf_ws_inactive[i] = render_text_to_surface(lbl, 22, 20, inact[0], inact[1], inact[2]);
		app->surf_ws_active[i] = render_text_to_surface(lbl, 22, 20, act[0], act[1], act[2]);
		app->surf_ws_w[i] = 22;
		app->surf_ws_h[i] = 20;
	}

	if (app->ws_area) {
		gtk_widget_queue_draw(app->ws_area);
	}
}

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct desk_widget {
	int type; /* 0=clock, 1=media, 2=sysmon, 3=weather, 4=note, 5=spectrum */
	int x, y, w, h;
	char note[512];
	GtkWidget *card;
	GtkWidget *draw;
	GtkWidget *tv;
};

static void append_v2_theme_css(GString *css, const struct bar_app *app, const struct m3_palette *m);
static void poll_ext_telemetry(struct bar_app *app);
static void fetch_weather_async(struct bar_app *app, bool force);
static void usage_load(struct bar_app *app);
static void usage_record_tick(struct bar_app *app);
static void rebuild_usage_list(struct bar_app *app);
static void sync_disp_preset_ui(struct bar_app *app);
static void on_disp_preset_clicked(GtkButton *btn, gpointer data);
static void on_disp_hz_scale_changed(GtkRange *range, gpointer data);
static void on_disp_preview_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data);
static void on_usage_chart_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data);
static void on_win_tab_clicked(GtkButton *btn, gpointer data);
static void on_radial_wifi_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data);
static void on_radial_bt_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data);
static gboolean on_conn_float_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data);
static void on_conn_toggle_wifi_list(GtkButton *btn, gpointer data);
static void on_conn_toggle_bt_list(GtkButton *btn, gpointer data);
static void on_conn_pwr_clicked(GtkButton *btn, gpointer data);
static void on_style2_clock_draw(cairo_t *cr, int w, int h, struct bar_app *app);
static void on_clock_orbit_drag_begin(GtkGestureDrag *g, double x, double y, gpointer data);
static void on_clock_orbit_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer data);
static void on_clock_orbit_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer data);
static gboolean on_clock_orbit_scroll(GtkEventControllerScroll *ctrl, double dx, double dy, gpointer data);
static void on_wifi_orbit_drag_begin(GtkGestureDrag *g, double x, double y, gpointer data);
static void on_wifi_orbit_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer data);
static void on_wifi_orbit_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer data);
static gboolean on_wifi_orbit_scroll(GtkEventControllerScroll *ctrl, double dx, double dy, gpointer data);
static void on_bt_orbit_drag_begin(GtkGestureDrag *g, double x, double y, gpointer data);
static void on_bt_orbit_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer data);
static void on_bt_orbit_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer data);
static gboolean on_bt_orbit_scroll(GtkEventControllerScroll *ctrl, double dx, double dy, gpointer data);
static void on_dock_style_btn_clicked(GtkButton *btn, gpointer data);
static void on_dock_glass_radius_changed(GtkRange *range, gpointer data);
static void on_dock_glass_alpha_changed(GtkRange *range, gpointer data);
static void on_dock_glass_blur_changed(GtkRange *range, gpointer data);
static void on_home_back_clicked(GtkButton *btn, gpointer data);
static void on_bar_style_btn_clicked(GtkButton *btn, gpointer data);
static void on_notch_clicked(GtkButton *btn, gpointer data);
static void on_open_widget_editor_clicked(GtkButton *btn, gpointer data);
static void apply_bar_style(struct bar_app *app);
static void sync_style_selector_ui(struct bar_app *app);
static void sync_bar_glass_controls_sensitive(struct bar_app *app);
static GtkWidget *build_single_hub_page(struct bar_app *app);
static void build_widget_window(struct bar_app *app, GtkApplication *gtk_app);
static void widget_update_input_region(struct bar_app *app);
static void set_widget_edit_mode(struct bar_app *app, bool edit);

static void apply_m3_theme_css_pal(struct bar_app *app, const struct m3_palette *m) {
	if (!app->css_provider) return;
	char sc[40], sch[40], schi[40], pri[40], onpri[40], pric[40], onpric[40];
	char ons[40], onsv[40], sc_hi[40];
	const char *sep_rgba = app->is_light_theme
		? "rgba(0, 0, 0, 0.08)" : "rgba(255, 255, 255, 0.07)";
	static char bar_bg_buf[96];
	const char *bar_bg_color = "transparent";
	int bar_bg_r = 0;
	if (app->bar_glass && app->bar_style == 0) {
		bar_bg_r = (app->bar_glass_radius >= 0 && app->bar_glass_radius <= 24)
			? app->bar_glass_radius : 12;
		double a = clamp_d((app->bar_glass_alpha > 0.01) ? app->bar_glass_alpha : 0.56, 0.10, 0.92);
		if (app->is_light_theme) {
			snprintf(bar_bg_buf, sizeof(bar_bg_buf), "rgba(248, 250, 252, %.2f)", a);
		} else {
			snprintf(bar_bg_buf, sizeof(bar_bg_buf), "rgba(14, 16, 20, %.2f)", a);
		}
		bar_bg_color = bar_bg_buf;
	}
	bool bar_use_dark_fg = app->is_light_theme;
	const char *sb_fg = bar_use_dark_fg
		? "rgba(20, 20, 24, 0.94)" : "rgba(245, 245, 247, 0.96)";
	const char *sb_shadow = "none";
	rgb_css(sc, sizeof(sc), m->on_surface, 0.14);
	rgb_css(sch, sizeof(sch), m->surface_container_high, 0.98);
	rgb_css(sc_hi, sizeof(sc_hi), m->surface_container_high, 0.85);
	rgb_css(schi, sizeof(schi), m->surface_container_highest, 1.0);
	rgb_css(pri, sizeof(pri), m->primary, 1.0);
	rgb_css(onpri, sizeof(onpri), m->on_primary, 1.0);
	rgb_css(pric, sizeof(pric), m->primary_container, 1.0);
	rgb_css(onpric, sizeof(onpric), m->on_primary_container, 1.0);
	rgb_css(ons, sizeof(ons), m->on_surface, 1.0);
	rgb_css(onsv, sizeof(onsv), m->on_surface_variant, 1.0);

	GString *css = g_string_new("");
	g_string_append_printf(css,
		"button { min-height: 0; min-width: 0; margin: 0; padding: 0; border: none; outline: none; background-image: none; background-color: transparent; box-shadow: none; }\n"
		"window.sb-window, window.di-overlay-win { background-color: transparent; background-image: none; border: none; border-width: 0; border-style: none; box-shadow: none; outline: none; }\n"
		".sb-root { margin: %s; padding: 0 6px; background-image: none; background-color: %s; border: none; border-width: 0; border-style: none; border-image: none; box-shadow: none; outline: none; border-radius: %dpx; font-family: 'JetBrainsMono Nerd Font', 'Source Han Sans CN', 'Adwaita Sans', monospace; font-size: 13.5px; color: %s; transition: background-color 240ms ease, color 340ms ease; }\n"
		/* Top bar items: macOS/iPadOS clean borderless style (no pills) */
		"button.sb-pill {"
		"  min-height: %dpx; min-width: 0; padding: 0 10px;"
		"  border: none; border-radius: 8px;"
		"  background-image: none; background-color: transparent;"
		"  box-shadow: none;"
		"  color: %s;"
		"  transition: transform 300ms cubic-bezier(0.22, 1.0, 0.36, 1), background-color 220ms ease, color 340ms ease, opacity 180ms ease;"
		"}\n"
		"button.sb-pill:hover {"
		"  background-image: none; background-color: %s;"
		"  border: none; box-shadow: none;"
		"}\n"
		"button.sb-pill:active { transform: scale(0.94); transition-duration: 120ms; }\n"
		"button.sb-pill-round { min-width: %dpx; min-height: %dpx; padding: 0; }\n"
		"button.sb-pill-dim { opacity: 0.52; }\n"
		".sb-lbl { font-weight: 600; font-size: 13.5px; color: %s; text-shadow: %s; transition: color 340ms ease; }\n"
		".sb-lbl-muted { font-weight: 500; font-size: 12.5px; color: %s; text-shadow: %s; transition: color 340ms ease; }\n"
		"button.sb-clock { padding: 0 12px; font-weight: 800; font-size: 15.5px; color: %s; }\n"
		"button.sb-clock label { color: %s; text-shadow: %s; transition: color 340ms ease; }\n"
		".sb-num { font-weight: 700; font-size: 13.5px; color: %s; text-shadow: %s; transition: color 340ms ease; }\n"
		/* Material You Islands & Win11 Menu: borderless tonal containers */
		".di-card-shell { background: transparent; font-family: 'Source Han Sans CN', 'Adwaita Sans', sans-serif; color: %s; transition: color 340ms ease; }\n"
		".di-page { padding: 14px 16px; }\n"
		".di-title { font-size: 14.5px; font-weight: 700; color: %s; transition: color 340ms ease; }\n"
		".di-subtitle { font-size: 11.5px; color: %s; transition: color 340ms ease; }\n"
		".di-hero-num { font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 26px; font-weight: 800; color: %s; transition: color 340ms ease; }\n"
		".di-tonal-card { background-color: %s; border: none; border-radius: 18px; padding: 10px 12px; transition: background-color 340ms ease; }\n"
		".di-badge-circle { background-color: %s; color: %s; border-radius: 9999px; min-width: 42px; min-height: 42px; transition: background-color 340ms ease, color 340ms ease; }\n"
		".di-search-wrap { background-color: %s; border: none; border-radius: 9999px; padding: 5px 14px; transition: background-color 340ms ease; }\n"
		"entry.di-search { background-image: none; background-color: transparent; border: none; box-shadow: none; outline: none; color: %s; font-size: 13px; transition: color 340ms ease; }\n"
		"button.di-chip {"
		"  background-image: none; background-color: %s; border: none; border-radius: 9999px;"
		"  padding: 5px 12px; font-size: 11.5px; font-weight: 600; color: %s;"
		"  transition: transform 180ms cubic-bezier(0.34, 1.56, 0.64, 1), background-color 340ms ease, color 340ms ease;"
		"}\n"
		"button.di-chip:hover { background-color: %s; transform: scale(1.04); }\n"
		"button.di-chip-active { background-color: %s; color: %s; }\n"
		"button.di-chip-active:hover { background-color: %s; color: %s; }\n"
		"button.di-theme-btn { min-width: 34px; min-height: 28px; padding: 0; }\n"
		"button.di-theme-btn:not(.di-chip-active) { background-color: transparent; }\n"
		".di-seg-wrap { background-color: %s; border: none; border-radius: 9999px; padding: 3px; transition: background-color 340ms ease; }\n"
		"button.di-fab {"
		"  background-image: none; background-color: %s; color: %s; border: none; border-radius: 14px;"
		"  min-width: 48px; min-height: 38px;"
		"  transition: transform 180ms cubic-bezier(0.34, 1.56, 0.64, 1), background-color 340ms ease, color 340ms ease;"
		"}\n"
		"button.di-fab:hover { transform: scale(1.06); }\n"
		"button.di-icon-btn {"
		"  background-image: none; background-color: %s; color: %s; border: none; border-radius: 9999px;"
		"  min-width: 34px; min-height: 34px;"
		"  transition: transform 180ms cubic-bezier(0.34, 1.56, 0.64, 1), background-color 340ms ease, color 340ms ease;"
		"}\n"
		"button.di-icon-btn:hover { background-color: %s; transform: scale(1.07); }\n"
		"button.cal-nav-btn { min-width: 26px; min-height: 26px; padding: 0; font-size: 15px; }\n"
		"button.win-pill { background-image: none; background-color: %s; color: %s; border: none; border-radius: 9999px; padding: 3px 10px; font-size: 11px; transition: background-color 340ms ease, color 340ms ease; }\n"
		"button.win-pill:hover { background-color: %s; }\n"
		"button.win-pill-active { background-color: %s; color: %s; font-weight: 700; }\n"
		".app-tile { border: none; border-radius: 16px; padding: 8px 4px; transition: transform 180ms cubic-bezier(0.34, 1.56, 0.64, 1), background-color 220ms ease; }\n"
		"button.di-app-tile { background-image: none; background-color: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.08); border-radius: 16px; padding: 10px; min-width: 58px; min-height: 58px; box-shadow: none; transition: transform 160ms cubic-bezier(0.34, 1.56, 0.64, 1), background-color 180ms ease, border-color 180ms ease; }\n"
		"button.di-app-tile:hover { background-color: rgba(255,255,255,0.13); transform: scale(1.06); }\n"
		"button.di-app-tile-active { background-color: rgba(137,180,250,0.22); border-color: rgba(137,180,250,0.65); }\n"
		"button.di-app-close { background-image: none; background-color: rgba(30,34,42,0.85); color: rgba(255,255,255,0.85); border: none; border-radius: 9999px; min-width: 18px; min-height: 18px; padding: 0; margin: 2px; font-size: 11px; font-weight: 700; box-shadow: none; transition: background-color 140ms ease, transform 140ms ease; }\n"
		"button.di-app-close:hover { background-color: #e05252; color: #ffffff; transform: scale(1.12); }\n"
		".media-cover-bar { min-width: 22px; min-height: 22px; border-radius: 9999px; }\n"
		".media-cover-isl { min-width: 54px; min-height: 54px; border-radius: 12px; }\n"
		".pwr-card { background-image: none; background-color: %s; color: %s; border: none; border-radius: 14px; padding: 10px 6px; box-shadow: none; transition: background-color 150ms ease, transform 150ms ease; }\n"
		".pwr-card:hover { background-color: %s; transform: scale(1.03); }\n"
		".pwr-danger { background-image: none; background-color: #c93b3b; color: #ffffff; border: none; border-radius: 14px; padding: 10px 6px; box-shadow: none; transition: background-color 150ms ease, transform 150ms ease; }\n"
		".pwr-danger:hover { background-color: #db4848; transform: scale(1.03); }\n"
		".pwr-badge { background-color: %s; color: %s; border-radius: 5px; padding: 1px 5px; font-size: 10px; font-weight: 700; }\n"
		".pwr-ico { font-size: 20px; }\n"
		".pwr-lbl { font-size: 12px; font-weight: 600; }\n"
		".hk-card { background-color: rgba(20, 23, 29, 0.88); border: 2px solid #7dc4e4; border-radius: 10px; padding: 14px 22px; box-shadow: 0 18px 48px rgba(0, 0, 0, 0.45); }\n"
		".hk-title { font-size: 14px; font-weight: 700; color: #f0f4fa; margin-bottom: 6px; }\n"
		".hk-key { font-family: 'JetBrainsMono Nerd Font', 'JetBrains Mono', monospace; font-size: 12.5px; color: #e2e8f0; min-width: 195px; }\n"
		".hk-desc { font-size: 12.5px; color: #dce3ed; }\n"
		"flowboxchild:selected { background-color: transparent; }\n"
		".app-tile:hover { background-color: %s; transform: scale(1.04); }\n"
		".app-tile:selected { background-color: %s; }\n"
		".app-tile-label { font-size: 11px; color: %s; transition: color 340ms ease; }\n"
		"button.di-row-btn { background-image: none; background-color: %s; border: none; border-radius: 12px; padding: 7px 12px; color: %s; font-size: 12px; transition: transform 160ms ease, background-color 340ms ease, color 340ms ease; }\n"
		"button.di-row-btn:hover { background-color: %s; }\n"
		"button.di-row-active { background-color: %s; color: %s; font-weight: 600; }\n"
		/* Thick Material You Slider */
		"scale { min-height: 22px; padding: 4px 0; }\n"
		"scale trough { min-height: 12px; min-width: 80px; border: none; border-radius: 9999px; background-color: %s; transition: background-color 340ms ease; }\n"
		"scale highlight { border-radius: 9999px; background-color: %s; transition: background-color 340ms ease; }\n"
		"scale slider, scale:hover slider { min-width: 16px; min-height: 16px; margin: -2px; border: 0 none transparent; border-width: 0; border-image: none; outline: none; background-image: none; border-radius: 9999px; background-color: %s; box-shadow: none; transition: background-color 340ms ease; }\n"
		/* M3 Switch */
		"switch { min-width: 44px; min-height: 24px; padding: 3px; border: 0 none transparent; box-shadow: none; outline: none; background-image: none; border-radius: 9999px; background-color: %s; transition: background-color 340ms ease; }\n"
		"switch:checked { background-color: %s; }\n"
		"switch slider, switch:hover slider { min-width: 18px; min-height: 18px; border: 0 none transparent; border-width: 0; border-image: none; box-shadow: none; outline: none; background-image: none; border-radius: 9999px; background-color: %s; transition: background-color 340ms ease; }\n"
		"switch:checked slider { background-color: %s; }\n"
		"calendar { background: transparent; color: %s; border: none; transition: color 340ms ease; }\n"
		/* Win11-style Context Menu Rows */
		".w11-menu-box { padding: 6px; }\n"
		"button.w11-item { background-image: none; background-color: transparent; border: none; border-radius: 10px; padding: 7px 10px; color: %s; font-size: 12.5px; font-weight: 500; transition: background-color 220ms ease, color 340ms ease; }\n"
		"button.w11-item:hover { background-color: %s; }\n"
		".w11-sep { background-color: %s; min-height: 1px; margin: 4px 8px; transition: background-color 340ms ease; }\n"
		"spinbutton.di-spin { background-image: none; background-color: %s; border: none; border-radius: 12px; box-shadow: none; padding: 2px 4px; color: %s; transition: background-color 340ms ease, color 340ms ease; }\n"
		"spinbutton.di-spin text { background-image: none; background-color: transparent; border: none; box-shadow: none; outline: none; color: %s; font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 12.5px; font-weight: 700; min-width: 40px; transition: color 340ms ease; }\n"
		"spinbutton.di-spin button { min-width: 22px; min-height: 24px; border: none; border-radius: 8px; background-image: none; background-color: transparent; color: %s; transition: background-color 180ms ease, color 340ms ease; }\n"
		"spinbutton.di-spin button:hover { background-color: %s; }\n",
		(app->bar_glass && app->bar_style == 0) ? "4px 0 2px 0" : "0",
		bar_bg_color, bar_bg_r, sb_fg,
		PILL_H, ons, sc,
		PILL_H, PILL_H,
		sb_fg, sb_shadow, sb_fg, sb_shadow, sb_fg, sb_fg, sb_shadow, sb_fg, sb_shadow,
		ons, ons, onsv, ons,
		sc_hi, pric, onpric, sch, ons,
		sch, onsv, schi, pri, onpri, pri, onpri,
		sc_hi,
		pri, onpri,
		sch, ons, schi,
		sch, onsv, schi, pric, onpric,
		app->is_light_theme ? "rgba(0,0,0,0.06)" : "rgba(255,255,255,0.06)",
		app->is_light_theme ? "#181c24" : "#e6edf3",
		app->is_light_theme ? "rgba(0,0,0,0.12)" : "rgba(255,255,255,0.12)",
		app->is_light_theme ? "rgba(0,0,0,0.10)" : "rgba(0,0,0,0.35)",
		app->is_light_theme ? "rgba(24,28,36,0.85)" : "rgba(255,255,255,0.85)",
		sch, pric, ons,
		sc_hi, ons, sch, pric, onpric,
		schi, pri, ons,
		schi, pri, onsv, onpri,
		ons,
		ons, sch, sep_rgba,
		sch, ons, ons, onsv, schi);

	/* Redesigned Control Center-style capsule volume panel */
	g_string_append_printf(css,
		".audio-cc-page { padding: 14px 16px 14px 16px; }\n"
		".audio-cc-title { font-size: 13.5px; font-weight: 700; color: %s; letter-spacing: 0.2px; transition: color 340ms ease; }\n"
		".audio-cc-pct { font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 14px; font-weight: 700; color: %s; margin-right: 2px; transition: color 340ms ease; }\n"
		"button.audio-cc-icon-btn { min-width: 30px; min-height: 30px; padding: 0; border-radius: 9999px; background-color: %s; color: %s; }\n"
		"button.audio-cc-icon-btn:hover { background-color: %s; transform: scale(1.06); }\n"
		"scale.audio-cc-scale { min-height: 38px; padding: 0; }\n"
		"scale.audio-cc-scale trough { min-height: 38px; border: none; border-radius: 9999px; padding: 0; background-color: %s; transition: background-color 260ms ease; }\n"
		"scale.audio-cc-scale highlight { min-height: 38px; border: none; border-radius: 9999px; background-color: %s; transition: background-color 220ms ease; }\n"
		"scale.audio-cc-scale slider, scale.audio-cc-scale:hover slider { min-width: 0; min-height: 0; margin: 0; padding: 0; border: 0 none transparent; border-width: 0; border-image: none; outline: none; background-image: none; background-color: transparent; box-shadow: none; opacity: 0; }\n"
		".audio-cc-sinks { padding: 3px; border-radius: 9999px; min-height: 34px; }\n"
		".audio-cc-sinks button.di-theme-btn { min-height: 28px; padding: 0 10px; border-radius: 9999px; }\n",
		ons, pri,
		sch, ons, schi,
		sc_hi, pri);

	if (app->is_light_theme) {
		g_string_append(css,
			".wp-page { padding: 14px 18px 16px 18px; }\n"
			".wp-search-bar { background-color: rgba(0,0,0,0.06); border: 1px solid rgba(0,0,0,0.10); border-radius: 10px; padding: 6px 12px; }\n"
			".wp-search-title { color: rgba(20,24,32,0.96); font-size: 15px; font-weight: 700; margin-right: 10px; }\n"
			"entry.wp-search-entry { background-image: none; background-color: transparent; border: none; box-shadow: none; outline: none; color: rgba(24,28,36,0.94); font-size: 13.5px; caret-color: rgba(20,24,32,0.95); }\n"
			"entry.wp-search-entry placeholder { color: rgba(60,68,82,0.52); }\n"
			"button.wp-browse-btn { min-width: 28px; min-height: 28px; padding: 0 8px; border-radius: 8px; border: none; background-image: none; background-color: rgba(0,0,0,0.07); color: rgba(24,28,36,0.88); font-size: 13px; font-weight: 600; transition: background-color 140ms ease; }\n"
			"button.wp-browse-btn:hover { background-color: rgba(0,0,0,0.14); }\n"
			"flowbox.wp-grid { background: transparent; padding: 4px 2px; }\n"
			"flowbox.wp-grid flowboxchild { padding: 0; margin: 0; background: transparent; border: none; outline: none; box-shadow: none; }\n"
			"flowbox.wp-grid flowboxchild:selected { background: transparent; outline: none; }\n"
			".wp-card { padding: 10px 10px 8px 10px; border-radius: 12px; border: 1.5px solid transparent; background-color: transparent; transition: background-color 150ms ease, border-color 150ms ease; }\n"
			".wp-card:hover { background-color: rgba(0,0,0,0.06); border-color: rgba(0,0,0,0.22); }\n"
			".wp-card-active { background-color: rgba(0,0,0,0.09); border-color: rgba(20,24,32,0.72); }\n"
			".wp-card-active:hover { background-color: rgba(0,0,0,0.12); border-color: rgba(20,24,32,0.86); }\n"
			".wp-thumb-frame { border-radius: 6px; background-color: rgba(0,0,0,0.10); }\n"
			".wp-folder-frame { border-radius: 8px; background-color: rgba(0,0,0,0.06); border: 1px solid rgba(0,0,0,0.10); }\n"
			".wp-mp4-badge { background-color: rgba(16,20,28,0.80); color: rgba(245,248,252,0.96); border: 1px solid rgba(255,255,255,0.24); border-radius: 6px; padding: 2px 6px; font-size: 9.5px; font-weight: 800; letter-spacing: 0.4px; margin: 6px; }\n"
			".wp-name { color: rgba(30,36,46,0.90); font-size: 11.5px; font-weight: 500; margin-top: 6px; }\n"
			".wp-card-active .wp-name { color: #0f172a; font-weight: 600; }\n"
			".wp-empty { color: rgba(60,68,82,0.72); font-size: 13px; margin: 40px 0; }\n");
	} else {
		g_string_append(css,
			".wp-page { padding: 14px 18px 16px 18px; }\n"
			".wp-search-bar { background-color: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.10); border-radius: 10px; padding: 6px 12px; }\n"
			".wp-search-title { color: rgba(242,245,248,0.96); font-size: 15px; font-weight: 700; margin-right: 10px; }\n"
			"entry.wp-search-entry { background-image: none; background-color: transparent; border: none; box-shadow: none; outline: none; color: rgba(235,240,245,0.94); font-size: 13.5px; caret-color: rgba(242,245,248,0.95); }\n"
			"entry.wp-search-entry placeholder { color: rgba(205,214,224,0.48); }\n"
			"button.wp-browse-btn { min-width: 28px; min-height: 28px; padding: 0 8px; border-radius: 8px; border: none; background-image: none; background-color: rgba(255,255,255,0.08); color: rgba(235,240,245,0.88); font-size: 13px; font-weight: 600; transition: background-color 140ms ease; }\n"
			"button.wp-browse-btn:hover { background-color: rgba(255,255,255,0.18); }\n"
			"flowbox.wp-grid { background: transparent; padding: 4px 2px; }\n"
			"flowbox.wp-grid flowboxchild { padding: 0; margin: 0; background: transparent; border: none; outline: none; box-shadow: none; }\n"
			"flowbox.wp-grid flowboxchild:selected { background: transparent; outline: none; }\n"
			".wp-card { padding: 10px 10px 8px 10px; border-radius: 12px; border: 1.5px solid transparent; background-color: transparent; transition: background-color 150ms ease, border-color 150ms ease; }\n"
			".wp-card:hover { background-color: rgba(255,255,255,0.08); border-color: rgba(255,255,255,0.34); }\n"
			".wp-card-active { background-color: rgba(255,255,255,0.11); border-color: rgba(255,255,255,0.82); }\n"
			".wp-card-active:hover { background-color: rgba(255,255,255,0.14); border-color: rgba(255,255,255,0.92); }\n"
			".wp-thumb-frame { border-radius: 6px; background-color: rgba(0,0,0,0.28); }\n"
			".wp-folder-frame { border-radius: 8px; background-color: rgba(255,255,255,0.09); border: 1px solid rgba(255,255,255,0.10); }\n"
			".wp-mp4-badge { background-color: rgba(16,20,28,0.78); color: rgba(245,248,252,0.95); border: 1px solid rgba(255,255,255,0.24); border-radius: 6px; padding: 2px 6px; font-size: 9.5px; font-weight: 800; letter-spacing: 0.4px; margin: 6px; }\n"
			".wp-name { color: rgba(226,232,240,0.88); font-size: 11.5px; font-weight: 500; margin-top: 6px; }\n"
			".wp-card-active .wp-name { color: #ffffff; font-weight: 600; }\n"
			".wp-empty { color: rgba(210,218,228,0.68); font-size: 13px; margin: 40px 0; }\n");
	}

	/* Google-style bottom Dock & App Drawer CSS (adaptive light/dark M3) */
	{
		char dock_bg[64], dock_drw_bg[64], dock_bdr[64], dock_hover[64];
		char dock_ind_run[64], dock_tip_bg[64], dock_tip_fg[64];
		rgb_css(dock_bg, sizeof(dock_bg), m->surface_container, 1.0);
		rgb_css(dock_drw_bg, sizeof(dock_drw_bg), m->surface, 1.0);
		snprintf(dock_bdr, sizeof(dock_bdr), "%s",
			app->is_light_theme ? "rgba(0,0,0,0.09)" : "rgba(255,255,255,0.11)");
		snprintf(dock_hover, sizeof(dock_hover), "%s",
			app->is_light_theme ? "rgba(0,0,0,0.07)" : "rgba(255,255,255,0.10)");
		rgb_css(dock_ind_run, sizeof(dock_ind_run), m->on_surface_variant, 0.78);
		rgb_css(dock_tip_bg, sizeof(dock_tip_bg), m->surface_container_highest, 0.96);
		rgb_css(dock_tip_fg, sizeof(dock_tip_fg), m->on_surface, 0.96);

		g_string_append_printf(css,
			".dock-shell { background-color: %s; border: none; border-top: 1px solid %s; border-radius: 0; padding: 0 16px; box-shadow: none; transition: border-color 150ms ease, background-color 200ms ease; }\n"
			".dock-shell-drop { border-top: 2px solid %s; }\n"
			".dock-drop-bar { min-width: 3px; min-height: 26px; border-radius: 2px; background-color: %s; }\n"
			".dock-sep { min-width: 1px; min-height: 22px; background-color: %s; margin: 0 6px; }\n"
			"button.dock-drawer-btn { min-width: 44px; min-height: 44px; border-radius: 11px; background-color: transparent; border: none; transition: transform 160ms cubic-bezier(0.2, 0.8, 0.2, 1), background-color 140ms ease; }\n"
			"button.dock-drawer-btn:hover { background-color: %s; transform: scale(1.12); }\n"
			"button.dock-drawer-btn-open { background-color: %s; }\n"
			"button.dock-item { min-width: 44px; min-height: 44px; padding: 0; border-radius: 11px; background-color: transparent; border: none; transition: transform 95ms cubic-bezier(0.2, 0.8, 0.2, 1), background-color 140ms ease; }\n"
			"button.dock-item:active { transform: scale(1.04) translateY(-1px); }\n"
			"button.dock-mag-0  { transform: scale(1.00) translateY(0px); }\n"
			"button.dock-mag-1  { transform: scale(1.03) translateY(-0.5px); }\n"
			"button.dock-mag-2  { transform: scale(1.06) translateY(-1.2px); }\n"
			"button.dock-mag-3  { transform: scale(1.10) translateY(-1.8px); }\n"
			"button.dock-mag-4  { transform: scale(1.14) translateY(-2.5px); }\n"
			"button.dock-mag-5  { transform: scale(1.17) translateY(-3.2px); }\n"
			"button.dock-mag-6  { transform: scale(1.21) translateY(-3.8px); }\n"
			"button.dock-mag-7  { transform: scale(1.24) translateY(-4.5px); }\n"
			"button.dock-mag-8  { transform: scale(1.28) translateY(-5.2px); }\n"
			"button.dock-mag-9  { transform: scale(1.31) translateY(-5.8px); }\n"
			"button.dock-mag-10 { transform: scale(1.34) translateY(-6.5px); }\n"
			".dock-ind-wrap { min-height: 3px; margin-top: -2px; }\n"
			".dock-ind-none { min-width: 4px; min-height: 3px; background-color: transparent; }\n"
			".dock-ind-run { min-width: 5px; min-height: 3px; border-radius: 2px; background-color: %s; }\n"
			".dock-ind-focus { min-width: 14px; min-height: 3px; border-radius: 2px; background-color: %s; }\n"
			".dock-tip-card { background-color: %s; color: %s; border: 1px solid %s; border-radius: 10px; padding: 4px 10px; font-size: 12px; font-weight: 600; box-shadow: 0 4px 14px rgba(0,0,0,0.22); }\n"
			".dock-drawer-card { background-color: transparent; border: none; border-radius: 0; padding: 12px 34px 0 34px; box-shadow: none; }\n"
			".dock-drawer-handle { min-width: 38px; min-height: 4px; border-radius: 2px; background-color: %s; margin-top: 2px; margin-bottom: 18px; }\n"
			"flowbox.dock-drawer-grid { background-color: transparent; padding-bottom: 32px; }\n"
			"flowbox.dock-drawer-grid flowboxchild { padding: 4px; margin: 0; background: transparent; border: none; outline: none; box-shadow: none; }\n"
			"button.dock-app-tile { border-radius: 20px; padding: 12px 8px 10px 8px; background-color: transparent; border: none; transition: background-color 140ms ease, transform 160ms cubic-bezier(0.2, 0.8, 0.2, 1); }\n"
			"button.dock-app-tile:hover { background-color: %s; transform: scale(1.07); }\n"
			".dock-app-lbl { color: %s; font-size: 12px; font-weight: 500; margin-top: 8px; }\n"
			"popover.dock-ctx > contents { background-color: %s; border: 1px solid %s; border-radius: 18px; padding: 6px; box-shadow: 0 8px 26px rgba(0,0,0,0.24); }\n"
			".dock-ctx-bar { border-bottom: 1px solid %s; padding-bottom: 4px; margin-bottom: 2px; }\n"
			"button.dock-ctx-ico { min-width: 40px; min-height: 36px; border-radius: 12px; color: %s; background-color: transparent; }\n"
			"button.dock-ctx-ico:hover { background-color: %s; }\n"
			"button.dock-ctx-btn { padding: 8px 14px; border-radius: 10px; color: %s; font-size: 12.5px; font-weight: 500; background-color: transparent; }\n"
			"button.dock-ctx-btn:hover { background-color: %s; }\n"
			"button.dock-ctx-danger { color: #ef4444; }\n",
			dock_bg, dock_bdr,
			pri, pri,
			dock_bdr,
			dock_hover,
			dock_hover,
			dock_ind_run, pri,
			dock_tip_bg, dock_tip_fg, dock_bdr,
			dock_ind_run,
			dock_hover, ons,
			dock_drw_bg, dock_bdr, dock_bdr,
			ons, dock_hover,
			ons, dock_hover);
	}

	append_v2_theme_css(css, app, m);

	gtk_css_provider_load_from_string(app->css_provider, css->str);
	g_string_free(css, TRUE);
}

static void cairo_rounded_rect(cairo_t *cr, double x, double y,
		double w, double h, double r) {
	if (r > w * 0.5) r = w * 0.5;
	if (r > h * 0.5) r = h * 0.5;
	if (r < 0.0) r = 0.0;
	cairo_new_sub_path(cr);
	cairo_arc(cr, x + w - r, y + r, r, -G_PI_2, 0);
	cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI_2);
	cairo_arc(cr, x + r, y + h - r, r, G_PI_2, G_PI);
	cairo_arc(cr, x + r, y + r, r, G_PI, 3.0 * G_PI_2);
	cairo_close_path(cr);
}

static void free_win_entry(gpointer data) {
	struct win_entry *w = data;
	g_free(w->id);
	g_free(w->app_id);
	g_free(w->title);
	g_free(w);
}

static void free_launcher_item(gpointer data) {
	struct launcher_item *item = data;
	if (item->app) g_object_unref(item->app);
	g_free(item->search_haystack);
	g_free(item->cats_lower);
	g_free(item);
}

static void resolve_assets_dir(struct bar_app *app) {
	static const char *const probes[] = {
		"archlinux_logo.svg", "linux_icon.svg", "bluetooth.svg"
	};
	char exe_path[1024] = {0};
	ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
	if (len > 0) {
		exe_path[len] = '\0';
		char *dir = dirname(exe_path);
		char probe[1280];
		for (size_t i = 0; i < sizeof(probes) / sizeof(probes[0]); i++) {
			snprintf(probe, sizeof(probe), "%s/assets/%s", dir, probes[i]);
			if (access(probe, R_OK) == 0) {
				snprintf(app->assets_dir, sizeof(app->assets_dir), "%s/assets", dir);
				return;
			}
			snprintf(probe, sizeof(probe), "%s/%s", dir, probes[i]);
			if (access(probe, R_OK) == 0) {
				snprintf(app->assets_dir, sizeof(app->assets_dir), "%s", dir);
				return;
			}
			snprintf(probe, sizeof(probe), "%s/../share/kasumi/assets/%s", dir, probes[i]);
			if (access(probe, R_OK) == 0) {
				snprintf(app->assets_dir, sizeof(app->assets_dir), "%s/../share/kasumi/assets", dir);
				return;
			}
		}
	}
	static const char *const sys_dirs[] = {
		"/usr/local/share/kasumi/assets",
		"/usr/share/kasumi/assets",
		"./assets"
	};
	for (size_t d = 0; d < sizeof(sys_dirs) / sizeof(sys_dirs[0]); d++) {
		char probe[1280];
		for (size_t i = 0; i < sizeof(probes) / sizeof(probes[0]); i++) {
			snprintf(probe, sizeof(probe), "%s/%s", sys_dirs[d], probes[i]);
			if (access(probe, R_OK) == 0) {
				snprintf(app->assets_dir, sizeof(app->assets_dir), "%s", sys_dirs[d]);
				return;
			}
		}
	}
	snprintf(app->assets_dir, sizeof(app->assets_dir), ".");
}

static bool str_has_word(const char *haystack, const char *word) {
	if (!haystack || !word) return false;
	size_t wlen = strlen(word);
	const char *p = haystack;
	while (*p) {
		while (*p && !isalnum((unsigned char)*p) && *p != '-' && *p != '_') p++;
		if (!*p) break;
		const char *start = p;
		while (*p && (isalnum((unsigned char)*p) || *p == '-' || *p == '_')) p++;
		if ((size_t)(p - start) == wlen && g_ascii_strncasecmp(start, word, wlen) == 0) {
			return true;
		}
	}
	return false;
}

static void parse_os_release_val(const char *src, char *dst, size_t dst_sz) {
	while (*src == ' ' || *src == '\t') src++;
	size_t len = strlen(src);
	while (len > 0 && (src[len - 1] == '\n' || src[len - 1] == '\r' ||
			src[len - 1] == ' ' || src[len - 1] == '\t')) {
		len--;
	}
	if (len >= 2 && ((src[0] == '"' && src[len - 1] == '"') ||
			(src[0] == '\'' && src[len - 1] == '\''))) {
		src++;
		len -= 2;
	}
	if (len >= dst_sz) len = dst_sz - 1;
	memcpy(dst, src, len);
	dst[len] = '\0';
}

static const char *distro_svg_for_ids(const char *id, const char *id_like) {
	if (id && id[0]) {
		if (g_ascii_strcasecmp(id, "arch") == 0 ||
				g_ascii_strcasecmp(id, "archarm") == 0 ||
				g_ascii_strcasecmp(id, "arch32") == 0) {
			return "archlinux_logo.svg";
		}
		if (g_ascii_strcasecmp(id, "ubuntu") == 0 ||
				g_ascii_strcasecmp(id, "kubuntu") == 0 ||
				g_ascii_strcasecmp(id, "xubuntu") == 0 ||
				g_ascii_strcasecmp(id, "lubuntu") == 0 ||
				g_ascii_strcasecmp(id, "ubuntustudio") == 0) {
			return "linux_ubuntu.svg";
		}
		if (g_ascii_strcasecmp(id, "debian") == 0) return "linux_debian.svg";
		if (g_ascii_strcasecmp(id, "fedora") == 0) return "linux_fedora.svg";
		if (g_ascii_strcasecmp(id, "linuxmint") == 0 ||
				g_ascii_strcasecmp(id, "mint") == 0) {
			return "linux_mint.svg";
		}
		if (g_ascii_strcasecmp(id, "rhel") == 0 ||
				g_ascii_strcasecmp(id, "redhat") == 0) {
			return "linux_redhat.svg";
		}
		if (g_ascii_strcasecmp(id, "centos") == 0) return "centos_icon.svg";
		if (g_ascii_strcasecmp(id, "rocky") == 0) return "rocky_linux.svg";
		if (g_ascii_strcasecmp(id, "kali") == 0) return "kalilinux_logo.svg";
		if (g_ascii_strncasecmp(id, "opensuse", 8) == 0 ||
				g_ascii_strcasecmp(id, "sles") == 0 ||
				g_ascii_strcasecmp(id, "suse") == 0) {
			return "opensuse_logo.svg";
		}
		if (g_ascii_strcasecmp(id, "zorin") == 0) return "zorin_logo.svg";
		if (g_ascii_strcasecmp(id, "android") == 0) return "android-os.svg";
	}
	if (id_like && id_like[0]) {
		if (str_has_word(id_like, "arch") || str_has_word(id_like, "archlinux")) {
			return "archlinux_logo.svg";
		}
		if (str_has_word(id_like, "ubuntu")) return "linux_ubuntu.svg";
		if (str_has_word(id_like, "debian")) return "linux_debian.svg";
		if (str_has_word(id_like, "rhel")) return "linux_redhat.svg";
		if (str_has_word(id_like, "centos")) return "centos_icon.svg";
		if (str_has_word(id_like, "fedora")) return "linux_fedora.svg";
		if (str_has_word(id_like, "opensuse") || str_has_word(id_like, "suse")) {
			return "opensuse_logo.svg";
		}
	}
	return "linux_icon.svg";
}

static const char *detect_distro_logo_filename(void) {
	const char *env_id = getenv("TINY_BAR_OS_ID");
	if (env_id && env_id[0]) {
		return distro_svg_for_ids(env_id, getenv("TINY_BAR_OS_ID_LIKE"));
	}
	const char *paths[] = {"/etc/os-release", "/usr/lib/os-release"};
	char id[128] = {0};
	char id_like[256] = {0};
	for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
		FILE *fp = fopen(paths[i], "r");
		if (!fp) continue;
		char line[512];
		while (fgets(line, sizeof(line), fp)) {
			if (strncmp(line, "ID=", 3) == 0 && !id[0]) {
				parse_os_release_val(line + 3, id, sizeof(id));
			} else if (strncmp(line, "ID_LIKE=", 8) == 0 && !id_like[0]) {
				parse_os_release_val(line + 8, id_like, sizeof(id_like));
			}
		}
		fclose(fp);
		if (id[0] || id_like[0]) break;
	}
	if (!id[0] && access("/system/build.prop", F_OK) == 0) {
		return "android-os.svg";
	}
	return distro_svg_for_ids(id, id_like);
}

static cairo_surface_t *render_text_to_surface(const char *txt,
		int logical_w, int logical_h, double r, double g, double b) {
	const int scale = 2;
	cairo_surface_t *surface = cairo_image_surface_create(
		CAIRO_FORMAT_ARGB32, logical_w * scale, logical_h * scale);
	cairo_t *cr = cairo_create(surface);
	cairo_scale(cr, (double)scale, (double)scale);

	PangoLayout *layout = pango_cairo_create_layout(cr);
	PangoFontDescription *desc = pango_font_description_from_string(
		"JetBrainsMono Nerd Font, JetBrains Mono, monospace Bold 11");
	pango_layout_set_font_description(layout, desc);
	pango_layout_set_text(layout, txt, -1);

	int pw = 0, ph = 0;
	pango_layout_get_pixel_size(layout, &pw, &ph);
	cairo_set_source_rgba(cr, r, g, b, 1.0);
	cairo_move_to(cr, ((double)logical_w - (double)pw) * 0.5,
		((double)logical_h - (double)ph) * 0.5);
	pango_cairo_show_layout(cr, layout);

	pango_font_description_free(desc);
	g_object_unref(layout);
	cairo_surface_flush(surface);
	cairo_destroy(cr);
	return surface;
}

static RsvgHandle *load_svg_file_handle(struct bar_app *app, const char *filename) {
	char path[1280];
	snprintf(path, sizeof(path), "%s/%s", app->assets_dir, filename);
	GError *err = NULL;
	RsvgHandle *h = rsvg_handle_new_from_file(path, &err);
	if (!h && err) g_error_free(err);
	return h;
}

static RsvgHandle *load_svg_mem_handle(const char *svg_data) {
	GError *err = NULL;
	RsvgHandle *h = rsvg_handle_new_from_data(
		(const guint8 *)svg_data, strlen(svg_data), &err);
	if (!h && err) g_error_free(err);
	return h;
}

static void draw_rsvg_tinted(cairo_t *cr, RsvgHandle *handle, int w, int h,
		bool tint, const double rgb[3]) {
	if (!handle || w <= 0 || h <= 0) return;
	RsvgRectangle vp = {0.0, 0.0, (double)w, (double)h};
	GError *err = NULL;
	if (!tint) {
		if (!rsvg_handle_render_document(handle, cr, &vp, &err) && err) {
			g_error_free(err);
		}
		return;
	}
	cairo_push_group(cr);
	if (rsvg_handle_render_document(handle, cr, &vp, &err)) {
		cairo_set_operator(cr, CAIRO_OPERATOR_IN);
		cairo_set_source_rgba(cr, rgb[0], rgb[1], rgb[2], 1.0);
		cairo_paint(cr);
	} else if (err) {
		g_error_free(err);
	}
	cairo_pop_group_to_source(cr);
	cairo_paint(cr);
}

static void on_vector_icon_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	struct bar_app *app = user_data;
	enum icon_color_role role = (enum icon_color_role)GPOINTER_TO_INT(
		g_object_get_data(G_OBJECT(area), "vec-role"));
	RsvgHandle *handle = g_object_get_data(G_OBJECT(area), "vec-handle");
	const struct m3_palette *m = &app->m3;
	double err_rgb[3] = {
		lerp_d(0.95, 0.70, app->theme_light_blend),
		lerp_d(0.72, 0.15, app->theme_light_blend),
		lerp_d(0.71, 0.12, app->theme_light_blend),
	};

	double bar_fg_c = lerp_d(0.96, 0.08, app->theme_light_blend);
	double bar_fg_rgb[3] = {bar_fg_c, bar_fg_c, bar_fg_c};

	bool tint = true;
	const double *rgb = m->on_surface;

	switch (role) {
	case ICON_ON_SURFACE:      rgb = m->on_surface; break;
	case ICON_DOCK_DRAWER: {
		static const double dock_glass_fg[3] = {0.95, 0.97, 1.00};
		rgb = (app->dock_style == 1) ? dock_glass_fg : m->on_surface;
		break;
	}
	case ICON_ON_SURFACE_VAR:  rgb = m->on_surface_variant; break;
	case ICON_ON_PRIMARY:      rgb = m->on_primary; break;
	case ICON_ON_PRIMARY_CONT: rgb = m->on_primary_container; break;
	case ICON_PRIMARY:         rgb = m->primary; break;
	case ICON_ERR:             rgb = err_rgb; break;
	case ICON_BAR_FG:          rgb = bar_fg_rgb; break;
	case ICON_DARK_CHIP: {
		static const double dark_chip_fg[3] = {0.10, 0.11, 0.10};
		rgb = dark_chip_fg;
		break;
	}
	case ICON_ARCH:
		handle = app->h_arch;
		rgb = (app->bar_style == 2) ? m->on_surface : bar_fg_rgb;
		break;
	case ICON_MEDIA_BAR:
		handle = app->media_playing ? app->h_pause : app->h_play;
		rgb = bar_fg_rgb;
		break;
	case ICON_MEDIA_PLAY:
		handle = app->media_playing ? app->h_pause : app->h_play;
		rgb = m->on_primary;
		break;
	case ICON_VOL_BAR:
		handle = app->h_hp;
		rgb = bar_fg_rgb;
		break;
	case ICON_VOL_MUTE:
		handle = app->cur_vol_muted ? app->h_mute : app->h_vol;
		rgb = m->on_surface;
		break;
	case ICON_MOON:
		handle = app->h_moon;
		rgb = app->is_light_theme ? m->on_surface : m->on_primary;
		break;
	case ICON_SUN:
		handle = app->h_sun;
		rgb = app->is_light_theme ? m->on_primary : m->on_surface;
		break;
	}

	draw_rsvg_tinted(cr, handle, width, height, tint, rgb);
}

static GtkWidget *make_vector_icon_ex(struct bar_app *app, RsvgHandle *shared_handle,
		const char *svg_mem, int size, enum icon_color_role role, bool register_slot) {
	GtkWidget *da = gtk_drawing_area_new();
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(da), size);
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(da), size);
	gtk_widget_set_valign(da, GTK_ALIGN_CENTER);
	gtk_widget_set_halign(da, GTK_ALIGN_CENTER);

	if (shared_handle) {
		g_object_set_data(G_OBJECT(da), "vec-handle", shared_handle);
	} else if (svg_mem) {
		RsvgHandle *h = load_svg_mem_handle(svg_mem);
		if (h) g_object_set_data_full(G_OBJECT(da), "vec-handle", h, g_object_unref);
	}
	g_object_set_data(G_OBJECT(da), "vec-role", GINT_TO_POINTER((int)role));
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da), on_vector_icon_draw, app, NULL);

	if (register_slot) {
		int max_slots = (int)(sizeof(app->vec_icons) / sizeof(app->vec_icons[0]));
		int slot = -1;
		for (int i = 0; i < app->num_vec_icons; i++) {
			if (app->vec_icons[i] == NULL) {
				slot = i;
				break;
			}
		}
		if (slot < 0 && app->num_vec_icons < max_slots) {
			slot = app->num_vec_icons++;
		}
		if (slot >= 0) {
			app->vec_icons[slot] = da;
			g_object_add_weak_pointer(G_OBJECT(da), (gpointer *)&app->vec_icons[slot]);
		}
	}
	return da;
}

static GtkWidget *make_vector_icon(struct bar_app *app, RsvgHandle *shared_handle,
		const char *svg_mem, int size, enum icon_color_role role) {
	return make_vector_icon_ex(app, shared_handle, svg_mem, size, role, true);
}

static void lerp_rgb3(double out[3], const double a[3], const double b[3], double t) {
	out[0] = lerp_d(a[0], b[0], t);
	out[1] = lerp_d(a[1], b[1], t);
	out[2] = lerp_d(a[2], b[2], t);
}

static void lerp_m3_palette(struct m3_palette *dst, const struct m3_palette *a,
		const struct m3_palette *b, double t) {
	lerp_rgb3(dst->surface, a->surface, b->surface, t);
	lerp_rgb3(dst->surface_container, a->surface_container, b->surface_container, t);
	lerp_rgb3(dst->surface_container_high, a->surface_container_high, b->surface_container_high, t);
	lerp_rgb3(dst->surface_container_highest, a->surface_container_highest, b->surface_container_highest, t);
	lerp_rgb3(dst->primary, a->primary, b->primary, t);
	lerp_rgb3(dst->on_primary, a->on_primary, b->on_primary, t);
	lerp_rgb3(dst->primary_container, a->primary_container, b->primary_container, t);
	lerp_rgb3(dst->on_primary_container, a->on_primary_container, b->on_primary_container, t);
	lerp_rgb3(dst->secondary_container, a->secondary_container, b->secondary_container, t);
	lerp_rgb3(dst->tertiary, a->tertiary, b->tertiary, t);
	lerp_rgb3(dst->on_surface, a->on_surface, b->on_surface, t);
	lerp_rgb3(dst->on_surface_variant, a->on_surface_variant, b->on_surface_variant, t);
}

static void tiny_morph_bin_set_bg(GtkWidget *w, const double *rgb, double alpha);
static void tiny_morph_bin_set_node_cache(GtkWidget *w, bool allow_cache);
static void tiny_morph_bin_invalidate_cache(GtkWidget *w, bool allow_cache);

static void queue_theme_redraws(struct bar_app *app) {
	if (app->ws_area) gtk_widget_queue_draw(app->ws_area);
	if (app->island_card) {
		tiny_morph_bin_set_bg(app->island_card, app->m3.surface,
			((app->island_page == ISLAND_LAUNCHER || app->island_page == ISLAND_WALLPAPER) ? 0.84 : 0.97) * app->isl_alpha);
		tiny_morph_bin_invalidate_cache(app->island_card, false);
		if (app->island_phase != ANIM_HIDDEN) {
			gtk_widget_queue_draw(app->island_card);
			if (app->island_win) gtk_widget_queue_draw(app->island_win);
		}
	}
	if (app->menu_card) {
		tiny_morph_bin_set_bg(app->menu_card, app->m3.surface_container, 0.97 * app->menu_alpha);
		tiny_morph_bin_invalidate_cache(app->menu_card, false);
		if (app->menu_phase != ANIM_HIDDEN) {
			gtk_widget_queue_draw(app->menu_card);
			if (app->menu_win) gtk_widget_queue_draw(app->menu_win);
		}
	}
	if (app->draw_card) {
		tiny_morph_bin_set_bg(app->draw_card, app->m3.surface, 0.96);
		tiny_morph_bin_invalidate_cache(app->draw_card, false);
		gtk_widget_queue_draw(app->draw_card);
	}
	if (app->draw_win) gtk_widget_queue_draw(app->draw_win);
	if (app->dock_drw_fade) gtk_widget_queue_draw(app->dock_drw_fade);
	if (app->dock_drawer_card) {
		if (app->dock_style == 1) {
			static const double glass_rgb[3] = {0.075, 0.105, 0.148};
			double bg_a = app->bar_glass ? 0.80 : 0.64;
			tiny_morph_bin_set_bg(app->dock_drawer_card, glass_rgb,
				(app->dock_drawer_open ? bg_a : bg_a * app->dd_alpha));
		} else {
			tiny_morph_bin_set_bg(app->dock_drawer_card, app->m3.surface,
				app->dock_drawer_open ? 1.0 : app->dd_alpha);
		}
		tiny_morph_bin_invalidate_cache(app->dock_drawer_card, false);
		gtk_widget_queue_draw(app->dock_drawer_card);
	}
	if (app->clock_tank_area) gtk_widget_queue_draw(app->clock_tank_area);
	if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
	for (int i = 0; i < app->num_vec_icons; i++) {
		if (app->vec_icons[i] && GTK_IS_WIDGET(app->vec_icons[i])) {
			gtk_widget_queue_draw(app->vec_icons[i]);
		}
	}
	if (app->wp_flow_box && GTK_IS_WIDGET(app->wp_flow_box)) {
		gtk_widget_queue_draw(app->wp_flow_box);
	}
	if (app->audio_sinks_box) {
		for (GtkWidget *c = gtk_widget_get_first_child(app->audio_sinks_box);
				c != NULL; c = gtk_widget_get_next_sibling(c)) {
			if (GTK_IS_BUTTON(c)) {
				GtkWidget *ico = gtk_button_get_child(GTK_BUTTON(c));
				if (ico) gtk_widget_queue_draw(ico);
			}
		}
	}
	if (app->bar_root) gtk_widget_queue_draw(app->bar_root);
	if (app->bar_win) gtk_widget_queue_draw(app->bar_win);
}

static gboolean on_theme_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	(void)widget;
	struct bar_app *app = user_data;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	if (app->theme_anim_start_us == 0) app->theme_anim_start_us = now_us;
	double raw_t = (double)(now_us - app->theme_anim_start_us) / 360000.0;
	if (raw_t < 0.0) raw_t = 0.0;
	if (raw_t > 1.0) raw_t = 1.0;

	/* Gentle ease-in-out fade */
	double e = raw_t * raw_t * (3.0 - 2.0 * raw_t);
	lerp_m3_palette(&app->m3, &app->m3_from, &app->m3_to, e);
	double tgt_blend = app->is_light_theme ? 1.0 : 0.0;
	app->theme_light_blend = app->theme_light_blend_from + (tgt_blend - app->theme_light_blend_from) * e;

	int target_step = (int)(raw_t * 5.0);
	if (target_step > app->theme_icon_step || raw_t >= 1.0) {
		app->theme_icon_step = target_step;
		rebuild_ws_surfaces(app);
	}
	queue_theme_redraws(app);

	if (raw_t >= 1.0) {
		app->m3 = app->m3_to;
		app->theme_light_blend = app->is_light_theme ? 1.0 : 0.0;
		app->theme_tick_id = 0;
		rebuild_ws_surfaces(app);
		queue_theme_redraws(app);
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static void sync_theme_buttons_ui(struct bar_app *app) {
	if (app->menu_moon_btn && app->menu_sun_btn) {
		if (app->is_light_theme) {
			gtk_widget_remove_css_class(app->menu_moon_btn, "di-chip-active");
			gtk_widget_add_css_class(app->menu_sun_btn, "di-chip-active");
		} else {
			gtk_widget_add_css_class(app->menu_moon_btn, "di-chip-active");
			gtk_widget_remove_css_class(app->menu_sun_btn, "di-chip-active");
		}
	}
}

static void start_theme_transition(struct bar_app *app, bool immediate) {
	compute_m3_palette(&app->m3_to, app->seed_r, app->seed_g, app->seed_b, app->is_light_theme);
	if (!app->theme_scheme_initialized || app->last_applied_light_theme != app->is_light_theme) {
		app->theme_scheme_initialized = true;
		app->last_applied_light_theme = app->is_light_theme;
		GtkSettings *settings = gtk_settings_get_default();
		if (settings) {
			g_object_set(settings, "gtk-interface-color-scheme",
				app->is_light_theme ? GTK_INTERFACE_COLOR_SCHEME_LIGHT : GTK_INTERFACE_COLOR_SCHEME_DARK,
				NULL);
		}
		const char *scheme = app->is_light_theme ? "prefer-light" : "prefer-dark";
		const char *const argv[] = {"gsettings", "set", "org.gnome.desktop.interface",
			"color-scheme", scheme, NULL};
		GSubprocess *proc = g_subprocess_newv(argv,
			G_SUBPROCESS_FLAGS_STDERR_SILENCE | G_SUBPROCESS_FLAGS_STDOUT_SILENCE, NULL);
		if (proc) g_object_unref(proc);
	}
	sync_theme_buttons_ui(app);

	if (immediate || !app->bar_win) {
		app->m3 = app->m3_to;
		app->theme_light_blend = app->is_light_theme ? 1.0 : 0.0;
		app->theme_light_blend_from = app->theme_light_blend;
		apply_m3_theme_css_pal(app, &app->m3_to);
		rebuild_ws_surfaces(app);
		queue_theme_redraws(app);
		return;
	}

	app->m3_from = app->m3;
	app->theme_light_blend_from = app->theme_light_blend;
	apply_m3_theme_css_pal(app, &app->m3_to);
	queue_theme_redraws(app);
	app->theme_anim_start_us = 0;
	app->theme_icon_step = 0;
	if (app->theme_tick_id == 0) {
		app->theme_tick_id = gtk_widget_add_tick_callback(
			app->bar_win, on_theme_tick, app, NULL);
	}
}

static void ipc_send(struct bar_app *app, const char *msg) {
	if (app->ipc_fd < 0 || !msg) return;
	size_t len = strlen(msg);
	size_t sent = 0;
	while (sent < len) {
		ssize_t n = write(app->ipc_fd, msg + sent, len - sent);
		if (n > 0) {
			sent += (size_t)n;
		} else if (n < 0 && errno == EINTR) {
			continue;
		} else {
			break;
		}
	}
}

static void run_fire_and_forget(const char *const argv[]) {
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_SILENCE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (proc) g_object_unref(proc);
}

/*
 * Material You Elastic Workspace Switcher
 * Glide timing & overshoot curve from Uiverse.io by chase2k25:
 * https://uiverse.io/chase2k25/slimy-chipmunk-97 (MIT License)
 */

static double cubic_bezier_eval(double x1, double y1, double x2, double y2, double x) {
	if (x <= 0.0) return 0.0;
	if (x >= 1.0) return 1.0;
	double t = x;
	for (int i = 0; i < 8; i++) {
		double u = 1.0 - t;
		double bx = 3.0 * u * u * t * x1 + 3.0 * u * t * t * x2 + t * t * t;
		double dbx = 3.0 * u * u * x1 + 6.0 * u * t * (x2 - x1) + 3.0 * t * t * (1.0 - x2);
		if (fabs(dbx) < 1e-6) break;
		t -= (bx - x) / dbx;
		t = clamp_d(t, 0.0, 1.0);
	}
	double u = 1.0 - t;
	return 3.0 * u * u * t * y1 + 3.0 * u * t * t * y2 + t * t * t;
}

static double ws_total_w(int count) {
	if (count < 1) count = 1;
	return WS_PAD_X * 2.0 + (double)count * WS_SEG_W;
}

static int ws_area_w(int count) {
	return (int)(ws_total_w(count) + WS_GLOW_PAD_X * 2.0);
}

static double ws_slot_x(int idx) {
	return WS_GLOW_PAD_X + WS_PAD_X + (double)idx * WS_SEG_W;
}

static void init_ws_layout_state(struct bar_app *app) {
	app->glider_x = ws_slot_x(app->active_ws);
	app->glider_from_x = app->glider_x;
	app->glider_prog = 1.0;
}

static void draw_ws_glyph_pair(cairo_t *cr, struct bar_app *app, int ws_idx,
		double cx, double cy, double inact_alpha, double act_alpha) {
	if (ws_idx < 0 || ws_idx >= MAX_WORKSPACES) return;
	double lw = (double)app->surf_ws_w[ws_idx];
	double lh = (double)app->surf_ws_h[ws_idx];
	if (inact_alpha > 0.01 && app->surf_ws_inactive[ws_idx]) {
		cairo_save(cr);
		cairo_translate(cr, cx - lw * 0.5, cy - lh * 0.5);
		cairo_scale(cr, 0.5, 0.5);
		cairo_set_source_surface(cr, app->surf_ws_inactive[ws_idx], 0, 0);
		cairo_paint_with_alpha(cr, inact_alpha);
		cairo_restore(cr);
	}
	if (act_alpha > 0.01 && app->surf_ws_active[ws_idx]) {
		cairo_save(cr);
		cairo_translate(cr, cx - lw * 0.5, cy - lh * 0.5);
		cairo_scale(cr, 0.5, 0.5);
		cairo_set_source_surface(cr, app->surf_ws_active[ws_idx], 0, 0);
		cairo_paint_with_alpha(cr, act_alpha);
		cairo_restore(cr);
	}
}

static void on_ws_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	const struct m3_palette *m = &app->m3;

	/* Gentle hover scale-up around center (no border, no neon glow) */
	double sc = lerp_d(1.0, 1.045, app->ws_hover_t);
	double cx_w = (double)width * 0.5;
	double cy_h = (double)height * 0.5;

	cairo_save(cr);
	cairo_translate(cr, cx_w, cy_h);
	cairo_scale(cr, sc, sc);
	cairo_translate(cr, -cx_w, -cy_h);

	double px = WS_GLOW_PAD_X;
	double py = WS_GLOW_PAD_Y;
	int n_ws = (app->num_workspaces >= 1) ? app->num_workspaces : 1;
	double pw = ws_total_w(n_ws);
	double ph = WS_PILL_H;
	bool is_s2 = (app->bar_style == 2);
	if (is_s2) {
		ph = 38.0;
		py = ((double)height - ph) * 0.5;
	}
	double pr = is_s2 ? 13.0 : 8.0;

	if (is_s2) {
		double bg_a = 0.92;
		cairo_rounded_rect(cr, px + 0.5, py + 0.5, pw - 1.0, ph - 1.0, pr);
		if (app->is_light_theme) {
			cairo_set_source_rgba(cr, 0.96, 0.97, 0.98, bg_a);
		} else {
			cairo_set_source_rgba(cr, 0.12, 0.12, 0.12, bg_a);
		}
		cairo_fill_preserve(cr);
		cairo_set_source_rgba(cr, app->is_light_theme ? 0.0 : 1.0,
			app->is_light_theme ? 0.0 : 1.0, app->is_light_theme ? 0.0 : 1.0, 0.08);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
	} else if (app->ws_hover_t > 0.01) {
		cairo_rounded_rect(cr, px, py, pw, ph, pr);
		cairo_set_source_rgba(cr, m->on_surface[0], m->on_surface[1], m->on_surface[2],
			0.12 * app->ws_hover_t);
		cairo_fill(cr);
	}

	/* Clip interior so glider overshoot stays inside pill smoothly */
	cairo_save(cr);
	cairo_rounded_rect(cr, px + 2.0, py + 2.0, pw - 4.0, ph - 4.0, is_s2 ? 10.0 : (ph - 4.0) * 0.5);
	cairo_clip(cr);

	double cy = py + ph * 0.5;
	double gh = is_s2 ? 30.0 : (ph - 6.0);
	double gy = cy - gh * 0.5;
	double gw = WS_SEG_W;
	double gx = app->glider_x;

	/* Solid clean Material You primary glider (rounded square matching Style-2 chips) */
	cairo_rounded_rect(cr, gx, gy, gw, gh, is_s2 ? 9.0 : gh * 0.5);
	cairo_set_source_rgb(cr, m->primary[0], m->primary[1], m->primary[2]);
	cairo_fill(cr);

	for (int i = 0; i < n_ws; i++) {
		double sx = ws_slot_x(i);
		double scx = sx + WS_SEG_W * 0.5;
		double overlap = clamp_d(1.0 - fabs(gx - sx) / (WS_SEG_W * 0.62), 0.0, 1.0);
		double inact_a = (i == app->hover_ws) ? 1.0 : 0.72;
		draw_ws_glyph_pair(cr, app, i, scx, cy,
			inact_a * (1.0 - overlap), overlap);

		bool occupied = ((app->occupied_mask & (1 << i)) != 0);
		if (occupied && overlap < 0.35) {
			cairo_arc(cr, scx, py + ph - 3.6, 1.5, 0, 2.0 * G_PI);
			cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2],
				0.78 * (1.0 - overlap));
			cairo_fill(cr);
		}
	}

	cairo_restore(cr);
	cairo_restore(cr);
}

static gint64 bar_nom_dt_us(const struct bar_app *app) {
	double hz = (app && app->out_mhz > 0) ? ((double)app->out_mhz / 1000.0) : 60.0;
	if (hz < 30.0) hz = 30.0;
	if (hz > 240.0) hz = 240.0;
	return (gint64)llround(1000000.0 / hz);
}

static gboolean on_ws_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	if (app->glider_start_us == 0) app->glider_start_us = now_us;
	gint64 nom_us = bar_nom_dt_us(app);
	gint64 dt_us = (app->ws_last_tick_us > 0) ? (now_us - app->ws_last_tick_us) : nom_us;
	if (dt_us <= 0 || dt_us > nom_us * 3) dt_us = nom_us;
	app->ws_last_tick_us = now_us;

	bool need_more = false;
	double target_x = ws_slot_x(app->active_ws);

	if (app->glider_prog < 1.0) {
		double u = clamp_d((double)(now_us - app->glider_start_us) / (double)WS_GLIDE_US, 0.0, 1.0);
		double e = cubic_bezier_eval(0.37, 1.95, 0.66, 0.56, u);
		app->glider_x = lerp_d(app->glider_from_x, target_x, e);
		app->glider_prog = u;
		if (u < 1.0) {
			need_more = true;
		} else {
			app->glider_x = target_x;
		}
	}

	double ht = app->ws_pill_hovered ? 1.0 : 0.0;
	if (fabs(app->ws_hover_t - ht) > 0.005) {
		double step = (double)dt_us / (double)WS_HOVER_US;
		app->ws_hover_t = (app->ws_hover_t < ht)
			? fmin(ht, app->ws_hover_t + step)
			: fmax(ht, app->ws_hover_t - step);
		need_more = true;
	} else {
		app->ws_hover_t = ht;
	}

	gtk_widget_queue_draw(widget);

	if (!need_more) {
		app->ws_last_tick_us = 0;
		app->ws_tick_id = 0;
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static void start_ws_glide_to(struct bar_app *app, int idx) {
	int n_ws = (app->num_workspaces >= 1) ? app->num_workspaces : 1;
	if (idx < 0 || idx >= n_ws) return;
	app->active_ws = idx;
	app->glider_from_x = app->glider_x;
	GdkFrameClock *fc = app->ws_area ? gtk_widget_get_frame_clock(app->ws_area) : NULL;
	app->glider_start_us = fc ? gdk_frame_clock_get_frame_time(fc) : 0;
	app->glider_prog = 0.0;
	if (app->ws_tick_id == 0 && app->ws_area) {
		app->ws_last_tick_us = app->glider_start_us;
		app->ws_tick_id = gtk_widget_add_tick_callback(app->ws_area, on_ws_tick, app, NULL);
	}
}

static void ensure_ws_hover_tick(struct bar_app *app) {
	if (app->ws_tick_id == 0 && app->ws_area) {
		GdkFrameClock *fc = gtk_widget_get_frame_clock(app->ws_area);
		app->ws_last_tick_us = fc ? (gdk_frame_clock_get_frame_time(fc) - bar_nom_dt_us(app)) : 0;
		app->ws_tick_id = gtk_widget_add_tick_callback(app->ws_area, on_ws_tick, app, NULL);
	}
}

static int hit_test_ws_slot(struct bar_app *app, double px, double py) {
	int n_ws = (app->num_workspaces >= 1) ? app->num_workspaces : 1;
	if (py < WS_GLOW_PAD_Y - 2.0 || py > WS_GLOW_PAD_Y + WS_PILL_H + 2.0) return -1;
	if (px < WS_GLOW_PAD_X || px > WS_GLOW_PAD_X + ws_total_w(n_ws)) return -1;
	int idx = (int)floor((px - WS_GLOW_PAD_X - WS_PAD_X) / WS_SEG_W);
	if (idx < 0) idx = 0;
	if (idx >= n_ws) idx = n_ws - 1;
	return idx;
}

static void on_ws_pressed(GtkGestureClick *gesture, int n_press, double x, double y,
		gpointer user_data) {
	(void)gesture; (void)n_press;
	struct bar_app *app = user_data;
	int n_ws = (app->num_workspaces >= 1) ? app->num_workspaces : 1;
	int target = hit_test_ws_slot(app, x, y);
	if (target >= 0 && target < n_ws && target != app->active_ws) {
		start_ws_glide_to(app, target);
		char cmd[32];
		snprintf(cmd, sizeof(cmd), "WS %d\n", target + 1);
		ipc_send(app, cmd);
	}
}

static void on_ws_motion(GtkEventControllerMotion *ctrl, double x, double y,
		gpointer user_data) {
	(void)ctrl;
	struct bar_app *app = user_data;
	int idx = hit_test_ws_slot(app, x, y);
	bool over = (idx >= 0);
	if (over != app->ws_pill_hovered) {
		app->ws_pill_hovered = over;
		ensure_ws_hover_tick(app);
	}
	if (idx != app->hover_ws) {
		app->hover_ws = idx;
		gtk_widget_queue_draw(app->ws_area);
	}
}

static void on_ws_leave(GtkEventControllerMotion *ctrl, gpointer user_data) {
	(void)ctrl;
	struct bar_app *app = user_data;
	if (app->ws_pill_hovered) {
		app->ws_pill_hovered = false;
		ensure_ws_hover_tick(app);
	}
	if (app->hover_ws != -1) {
		app->hover_ws = -1;
		gtk_widget_queue_draw(app->ws_area);
	}
}

static GtkWidget *make_pill_button(void) {
	GtkWidget *btn = gtk_button_new();
	gtk_widget_add_css_class(btn, "sb-pill");
	gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
	gtk_widget_set_focus_on_click(btn, FALSE);
	return btn;
}

/* --- Zero-Shadow Material You Surface & Morphing Scale Container --- */

static void draw_m3_surface_card(cairo_t *cr, const struct m3_palette *m,
		double x, double y, double w, double h, double r, double alpha, bool elevated) {
	if (alpha <= 0.01 || w <= 2.0 || h <= 2.0) return;

	const double *bg = elevated ? m->surface_container : m->surface;
	cairo_rounded_rect(cr, x, y, w, h, r);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.97 * alpha);
	cairo_fill(cr);
}

typedef struct _TinyMorphBin TinyMorphBin;
typedef struct _TinyMorphBinClass TinyMorphBinClass;

struct _TinyMorphBin {
	GtkWidget parent_instance;
	GtkWidget *child;
	int disp_w;
	int disp_h;
	int target_w;
	int target_h;
	int cached_cw;
	int cached_ch;
	int last_meas_tw;
	int last_meas_th;
	float corner_r;
	float content_alpha;
	bool has_gpu_bg;
	GdkRGBA bg_rgba;
	bool has_gpu_border;
	GdkRGBA border_rgba;
	float border_width;
	bool node_cache_allowed;
	GskRenderNode *cached_child_node;
};

struct _TinyMorphBinClass {
	GtkWidgetClass parent_class;
};

G_DEFINE_FINAL_TYPE(TinyMorphBin, tiny_morph_bin, GTK_TYPE_WIDGET)

static void tiny_morph_bin_dispose(GObject *obj) {
	TinyMorphBin *self = (TinyMorphBin *)obj;
	g_clear_pointer(&self->cached_child_node, gsk_render_node_unref);
	g_clear_pointer(&self->child, gtk_widget_unparent);
	G_OBJECT_CLASS(tiny_morph_bin_parent_class)->dispose(obj);
}

static void tiny_morph_bin_measure(GtkWidget *widget, GtkOrientation orientation,
		int for_size, int *minimum, int *natural,
		int *minimum_baseline, int *natural_baseline) {
	TinyMorphBin *self = (TinyMorphBin *)widget;
	(void)for_size;
	if (minimum_baseline) *minimum_baseline = -1;
	if (natural_baseline) *natural_baseline = -1;
	int v = (orientation == GTK_ORIENTATION_HORIZONTAL) ? self->disp_w : self->disp_h;
	if (v < 1) v = 1;
	if (minimum) *minimum = v;
	if (natural) *natural = v;
}

static void tiny_morph_bin_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
	TinyMorphBin *self = (TinyMorphBin *)widget;
	(void)width;
	(void)height;
	(void)baseline;
	if (!self->child || !gtk_widget_should_layout(self->child)) return;

	if (self->cached_cw <= 0 || self->last_meas_tw != self->target_w ||
			self->last_meas_th != self->target_h) {
		int min_cw = 0, nat_cw = 0, min_ch = 0, nat_ch = 0;
		gtk_widget_measure(self->child, GTK_ORIENTATION_HORIZONTAL, -1,
			&min_cw, &nat_cw, NULL, NULL);
		int cw = (self->target_w > min_cw) ? self->target_w : min_cw;
		if (cw < 1) cw = 1;
		gtk_widget_measure(self->child, GTK_ORIENTATION_VERTICAL, cw,
			&min_ch, &nat_ch, NULL, NULL);
		int ch = (self->target_h > min_ch) ? self->target_h : min_ch;
		if (ch < 1) ch = 1;
		self->cached_cw = cw;
		self->cached_ch = ch;
		self->last_meas_tw = self->target_w;
		self->last_meas_th = self->target_h;
	}
	gtk_widget_allocate(self->child, self->cached_cw, self->cached_ch, -1, NULL);
}

static void tiny_morph_bin_snapshot(GtkWidget *widget, GtkSnapshot *snapshot) {
	TinyMorphBin *self = (TinyMorphBin *)widget;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0) return;

	bool draw_bg = self->has_gpu_bg && self->bg_rgba.alpha > 0.005f;
	bool draw_child = self->child && gtk_widget_should_layout(self->child) &&
		self->content_alpha > 0.01f;
	bool draw_bdr = self->has_gpu_border && self->border_width > 0.1f && self->border_rgba.alpha > 0.005f;
	if (!draw_bg && !draw_child && !draw_bdr) return;

	GskRoundedRect rr;
	gsk_rounded_rect_init_from_rect(&rr,
		&GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)w, (float)h), self->corner_r);
	gtk_snapshot_push_rounded_clip(snapshot, &rr);

	if (draw_bg) {
		gtk_snapshot_append_color(snapshot, &self->bg_rgba,
			&GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)w, (float)h));
	}

	if (draw_child) {
		int cw = (self->cached_cw > 0) ? self->cached_cw : self->target_w;
		int ch = (self->cached_ch > 0) ? self->cached_ch : self->target_h;
		if (cw < 1) cw = 1;
		if (ch < 1) ch = 1;
		float sx = (float)w / (float)cw;
		float sy = (float)h / (float)ch;
		float sc = (sx < sy) ? sx : sy;
		if (sc < 0.05f) sc = 0.05f;
		bool is_unit = (fabsf(sc - 1.0f) < 0.004f &&
			abs(w - cw) <= 1 && abs(h - ch) <= 1);
		bool is_opaque = (self->content_alpha >= 0.995f);

		if (is_unit && is_opaque) {
			g_clear_pointer(&self->cached_child_node, gsk_render_node_unref);
			gtk_widget_snapshot_child(widget, self->child, snapshot);
		} else {
			gtk_snapshot_save(snapshot);
			if (!is_unit) {
				float dx = ((float)w - (float)cw * sc) * 0.5f;
				float dy = ((float)h - (float)ch * sc) * 0.5f;
				gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(dx, dy));
				gtk_snapshot_scale(snapshot, sc, sc);
			}
			if (!is_opaque) {
				gtk_snapshot_push_opacity(snapshot, self->content_alpha);
			}
			if (self->node_cache_allowed) {
				if (!self->cached_child_node) {
					GtkSnapshot *csnap = gtk_snapshot_new();
					gtk_widget_snapshot_child(widget, self->child, csnap);
					self->cached_child_node = gtk_snapshot_free_to_node(csnap);
				}
				if (self->cached_child_node) {
					gtk_snapshot_append_node(snapshot, self->cached_child_node);
				}
			} else {
				gtk_widget_snapshot_child(widget, self->child, snapshot);
			}
			if (!is_opaque) {
				gtk_snapshot_pop(snapshot);
			}
			gtk_snapshot_restore(snapshot);
		}
	}
	gtk_snapshot_pop(snapshot);

	if (draw_bdr) {
		float widths[4] = { self->border_width, self->border_width, self->border_width, self->border_width };
		GdkRGBA colors[4] = { self->border_rgba, self->border_rgba, self->border_rgba, self->border_rgba };
		gtk_snapshot_append_border(snapshot, &rr, widths, colors);
	}
}

static void tiny_morph_bin_class_init(TinyMorphBinClass *klass) {
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
	oc->dispose = tiny_morph_bin_dispose;
	wc->measure = tiny_morph_bin_measure;
	wc->size_allocate = tiny_morph_bin_size_allocate;
	wc->snapshot = tiny_morph_bin_snapshot;
}

static void tiny_morph_bin_init(TinyMorphBin *self) {
	self->disp_w = 120;
	self->disp_h = 40;
	self->target_w = 120;
	self->target_h = 40;
	self->last_meas_tw = -1;
	self->last_meas_th = -1;
	self->corner_r = 20.0f;
	self->content_alpha = 1.0f;
	self->node_cache_allowed = true;
}

static GtkWidget *tiny_morph_bin_new(GtkWidget *child) {
	TinyMorphBin *self = g_object_new(tiny_morph_bin_get_type(), NULL);
	self->child = child;
	if (child) gtk_widget_set_parent(child, GTK_WIDGET(self));
	return GTK_WIDGET(self);
}

static void tiny_morph_bin_set_bg(GtkWidget *w, const double *rgb, double alpha) {
	TinyMorphBin *self = (TinyMorphBin *)w;
	self->has_gpu_bg = true;
	self->bg_rgba.red = (float)rgb[0];
	self->bg_rgba.green = (float)rgb[1];
	self->bg_rgba.blue = (float)rgb[2];
	self->bg_rgba.alpha = (float)clamp_d(alpha, 0.0, 1.0);
}

static void tiny_morph_bin_set_border(GtkWidget *w, double r, double g, double b, double alpha, double width) {
	TinyMorphBin *self = (TinyMorphBin *)w;
	self->has_gpu_border = (alpha > 0.005 && width > 0.05);
	self->border_rgba.red = (float)r;
	self->border_rgba.green = (float)g;
	self->border_rgba.blue = (float)b;
	self->border_rgba.alpha = (float)clamp_d(alpha, 0.0, 1.0);
	self->border_width = (float)width;
}


static void tiny_morph_bin_invalidate_cache(GtkWidget *w, bool allow_cache) {
	TinyMorphBin *self = (TinyMorphBin *)w;
	g_clear_pointer(&self->cached_child_node, gsk_render_node_unref);
	self->last_meas_tw = -1;
	self->last_meas_th = -1;
	self->node_cache_allowed = allow_cache;
}

static void tiny_morph_bin_set_node_cache(GtkWidget *w, bool allow_cache) {
	TinyMorphBin *self = (TinyMorphBin *)w;
	if (!allow_cache && self->cached_child_node) {
		g_clear_pointer(&self->cached_child_node, gsk_render_node_unref);
	}
	self->node_cache_allowed = allow_cache;
}

static void tiny_morph_bin_update(GtkWidget *w, int dw, int dh, int tw, int th,
		double r, double content_alpha) {
	TinyMorphBin *self = (TinyMorphBin *)w;
	if (dw < 1) dw = 1;
	if (dh < 1) dh = 1;
	if (tw < 1) tw = 1;
	if (th < 1) th = 1;
	bool sz_changed = (self->disp_w != dw || self->disp_h != dh ||
		self->target_w != tw || self->target_h != th);
	if (self->target_w != tw || self->target_h != th) {
		g_clear_pointer(&self->cached_child_node, gsk_render_node_unref);
	}
	self->disp_w = dw;
	self->disp_h = dh;
	self->target_w = tw;
	self->target_h = th;
	self->corner_r = (float)r;
	self->content_alpha = (float)clamp_d(content_alpha, 0.0, 1.0);
	if (sz_changed) gtk_widget_queue_resize(w);
	gtk_widget_queue_draw(w);
}

static void on_island_bg_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	draw_m3_surface_card(cr, &app->m3, 0.0, 0.0, (double)width, (double)height,
		app->isl_r, app->isl_alpha, false);
}

static void update_surface_input_rect(GtkWidget *win, int x, int y, int w, int h) {
	GtkNative *nat = GTK_NATIVE(win);
	if (!nat) return;
	GdkSurface *surf = gtk_native_get_surface(nat);
	if (!surf) return;
	if (w <= 0 || h <= 0) {
		cairo_region_t *empty = cairo_region_create();
		gdk_surface_set_input_region(surf, empty);
		cairo_region_destroy(empty);
		return;
	}
	cairo_rectangle_int_t rc = {x, y, w, h};
	cairo_region_t *reg = cairo_region_create_rectangle(&rc);
	gdk_surface_set_input_region(surf, reg);
	cairo_region_destroy(reg);
}

static void spring_step(double *val, double *vel, double target, double k, double damp, double dt) {
	double accel = k * (target - *val) - damp * (*vel);
	*vel += accel * dt;
	*val += (*vel) * dt;
}

static void sync_island_widgets(struct bar_app *app) {
	int ix = (int)lround(app->isl_x);
	int iy = (int)lround(app->isl_y);
	int iw = (int)lround(app->isl_w);
	int ih = (int)lround(app->isl_h);
	if (iw < 2) iw = 2;
	if (ih < 2) ih = 2;

	double cw = (app->isl_cw > 1.0) ? app->isl_cw : 1.0;
	double ch = (app->isl_ch > 1.0) ? app->isl_ch : 1.0;
	double open_ratio = fmin(app->isl_w / cw, app->isl_h / ch);
	double content_alpha = clamp_d((open_ratio - 0.34) / 0.44, 0.0, 1.0) * app->isl_alpha;

	if (app->island_bg_area && gtk_widget_get_visible(app->island_bg_area)) {
		gtk_widget_set_visible(app->island_bg_area, FALSE);
	}
	tiny_morph_bin_set_bg(app->island_card, app->m3.surface,
		((app->island_page == ISLAND_LAUNCHER || app->island_page == ISLAND_WALLPAPER) ? 0.84 : 0.97) * app->isl_alpha);
	if (app->island_stack) {
		bool anim_phase = (app->island_phase == ANIM_OPENING || app->island_phase == ANIM_CLOSING);
		tiny_morph_bin_set_node_cache(app->island_card,
			anim_phase && !gtk_stack_get_transition_running(GTK_STACK(app->island_stack)));
	}
	gtk_fixed_move(GTK_FIXED(app->island_fixed), app->island_card, (double)ix, (double)iy);
	tiny_morph_bin_update(app->island_card, iw, ih,
		(int)lround(cw), (int)lround(ch), app->isl_r, content_alpha);

	if (app->island_phase != ANIM_CLOSING) {
		update_surface_input_rect(app->island_win, ix, iy, iw, ih);
	} else {
		update_surface_input_rect(app->island_win, 0, 0, 0, 0);
	}
}

static gboolean on_island_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	gint64 nom_us = bar_nom_dt_us(app);
	gint64 dt_us = (app->isl_last_us > 0) ? (now_us - app->isl_last_us) : nom_us;
	if (dt_us <= 0 || dt_us > nom_us * 3) dt_us = nom_us;
	if (dt_us > 33333) dt_us = 33333;
	app->isl_last_us = now_us;
	double dt = (double)dt_us / 1000000.0;

	double k = (app->island_phase == ANIM_CLOSING) ? 290.0 : 210.0;
	double damp = (app->island_phase == ANIM_CLOSING) ? 33.0 : 27.0;

	spring_step(&app->isl_x, &app->isl_vx, app->isl_tx, k, damp, dt);
	spring_step(&app->isl_y, &app->isl_vy, app->isl_ty, k, damp, dt);
	spring_step(&app->isl_w, &app->isl_vw, app->isl_tw, k, damp, dt);
	spring_step(&app->isl_h, &app->isl_vh, app->isl_th, k, damp, dt);
	if (app->isl_w < 40.0) app->isl_w = 40.0;
	if (app->isl_h < 24.0) app->isl_h = 24.0;

	app->isl_r = lerp_d(app->isl_r, app->isl_tr, 1.0 - exp(-15.0 * dt));
	double target_a = (app->island_phase == ANIM_CLOSING) ? 0.0 : 1.0;
	app->isl_alpha = lerp_d(app->isl_alpha, target_a, 1.0 - exp(-16.0 * dt));

	sync_island_widgets(app);

	bool settled = fabs(app->isl_x - app->isl_tx) < 0.6 &&
		fabs(app->isl_y - app->isl_ty) < 0.6 &&
		fabs(app->isl_w - app->isl_tw) < 0.6 &&
		fabs(app->isl_h - app->isl_th) < 0.6 &&
		fabs(app->isl_vx) < 5.0 && fabs(app->isl_vw) < 5.0 &&
		fabs(app->isl_alpha - target_a) < 0.025;

	if (settled) {
		app->isl_x = app->isl_tx;
		app->isl_y = app->isl_ty;
		app->isl_w = app->isl_tw;
		app->isl_h = app->isl_th;
		app->isl_r = app->isl_tr;
		app->isl_alpha = target_a;
		app->isl_vx = app->isl_vy = app->isl_vw = app->isl_vh = 0.0;
		app->isl_last_us = 0;
		app->isl_tick_id = 0;
		if (app->island_phase == ANIM_CLOSING) {
			app->island_phase = ANIM_HIDDEN;
			app->island_page = ISLAND_NONE;
			sync_island_widgets(app);
			gtk_widget_set_visible(app->island_win, FALSE);
			if (!app->bar_glass) ipc_send(app, "ISLAND_BLUR 0\n");
			ipc_send(app, "RESTORE_FOCUS\n");
		} else {
			app->island_phase = ANIM_OPEN;
			sync_island_widgets(app);
		}
		return G_SOURCE_REMOVE;
	}
	(void)widget;
	return G_SOURCE_CONTINUE;
}

static void get_island_page_dims(enum island_page page, double *w, double *h) {
	switch (page) {
	case ISLAND_LAUNCHER:   *w = 340.0; *h = 440.0; break;
	case ISLAND_NETWORK:
	case ISLAND_BLUETOOTH:  *w = 620.0; *h = 408.0; break;
	case ISLAND_AUDIO:      *w = 328.0; *h = 152.0; break;
	case ISLAND_MEDIA:      *w = 368.0; *h = 168.0; break;
	case ISLAND_CLOCK:      *w = 800.0; *h = 356.0; break;
	case ISLAND_POWER:      *w = 560.0; *h = 128.0; break;
	case ISLAND_HOME:       *w = 680.0; *h = 416.0; break;
	case ISLAND_WALLPAPER:  *w = 740.0; *h = 490.0; break;
	case ISLAND_WINDOWS:    *w = 640.0; *h = 430.0; break;
	case ISLAND_SINGLE_HUB: *w = 760.0; *h = 410.0; break;
	default:                *w = 320.0; *h = 220.0; break;
	}
}

static const char *island_page_name(enum island_page page) {
	switch (page) {
	case ISLAND_LAUNCHER:   return "launcher";
	case ISLAND_NETWORK:
	case ISLAND_BLUETOOTH:  return "connect";
	case ISLAND_AUDIO:      return "audio";
	case ISLAND_MEDIA:      return "media";
	case ISLAND_CLOCK:      return "clock";
	case ISLAND_POWER:      return "power";
	case ISLAND_HOME:       return "home";
	case ISLAND_WALLPAPER:  return "wallpaper";
	case ISLAND_WINDOWS:    return "windows";
	case ISLAND_SINGLE_HUB: return "singlehub";
	default:                return "launcher";
	}
}

static double get_pill_center_x(struct bar_app *app, GtkWidget *pill) {
	if (!pill || !app->bar_root) return 120.0;
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(pill, app->bar_root, &b)) return 120.0;
	return 10.0 + (double)b.origin.x + (double)b.size.width * 0.5;
}

static void hide_menu(struct bar_app *app);
static void refresh_network_bt_page(struct bar_app *app, bool rescan_wifi);
static void refresh_audio_page(struct bar_app *app);
static void poll_sys_telemetry(struct bar_app *app);
static gboolean on_media_eq_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data);
static void start_media_eq_capture(struct bar_app *app);
static void stop_media_eq_capture(struct bar_app *app);
static gboolean on_clock_tank_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data);
static void hide_wifi_pw_panel(struct bar_app *app);
static void poll_async_status(struct bar_app *app);
static void populate_wallpaper_grid(struct bar_app *app);

static void hide_island(struct bar_app *app) {
	if (!app->island_win || app->island_phase == ANIM_HIDDEN ||
			app->island_phase == ANIM_CLOSING) {
		return;
	}
	hide_wifi_pw_panel(app);
	int win_w = gtk_widget_get_width(app->bar_win);
	if (win_w < 640) win_w = 1280;
	double screen_w = (double)(win_w + 20);

	app->island_phase = ANIM_CLOSING;
	if (app->bar_style == 1) {
		app->isl_anchor_cx = screen_w * 0.5;
	}
	app->isl_tx = clamp_d(app->isl_anchor_cx - 72.0, 12.0, screen_w - 156.0);
	app->isl_ty = (app->bar_style == 1) ? 0.0 : 2.0;
	app->isl_tw = 144.0;
	app->isl_th = 34.0;
	app->isl_tr = 17.0;
	if (app->isl_tick_id == 0) {
		GdkFrameClock *fc = gtk_widget_get_frame_clock(app->island_win);
		app->isl_last_us = fc ? gdk_frame_clock_get_frame_time(fc) : 0;
		app->isl_tick_id = gtk_widget_add_tick_callback(
			app->island_win, on_island_tick, app, NULL);
	}
}

static void on_bar_root_pressed(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data) {
	(void)gesture; (void)n_press;
	struct bar_app *app = data;
	if (!app || app->island_phase == ANIM_HIDDEN || app->island_phase == ANIM_CLOSING) return;
	GtkWidget *picked = app->bar_root ? gtk_widget_pick(app->bar_root, x, y, GTK_PICK_DEFAULT) : NULL;
	for (GtkWidget *w = picked; w && w != app->bar_root; w = gtk_widget_get_parent(w)) {
		if (GTK_IS_BUTTON(w) || w == app->ws_area || w == app->media_eq_bar || w == app->s2_media_pill) {
			return;
		}
	}
	hide_island(app);
}

static void sync_conn_tab_ui(struct bar_app *app, bool show_bt) {
	if (!app->conn_sub_stack) return;
	if (show_bt) hide_wifi_pw_panel(app);
	gtk_stack_set_visible_child_name(GTK_STACK(app->conn_sub_stack),
		show_bt ? "bt" : "wifi");
	if (app->conn_seg_wifi && app->conn_seg_bt) {
		if (show_bt) {
			gtk_widget_remove_css_class(app->conn_seg_wifi, "di-chip-active");
			gtk_widget_add_css_class(app->conn_seg_bt, "di-chip-active");
		} else {
			gtk_widget_add_css_class(app->conn_seg_wifi, "di-chip-active");
			gtk_widget_remove_css_class(app->conn_seg_bt, "di-chip-active");
		}
	}
}

static bool is_hub_embedded_page(const struct bar_app *app, enum island_page p) {
	if (!app || app->bar_style != 1) return false;
	return (p == ISLAND_SINGLE_HUB || p == ISLAND_NETWORK ||
		p == ISLAND_BLUETOOTH || p == ISLAND_AUDIO ||
		p == ISLAND_WINDOWS || p == ISLAND_HOME ||
		p == ISLAND_WALLPAPER || p == ISLAND_POWER);
}

static void sync_hub_global_tabs(struct bar_app *app, enum island_page page) {
	if (!app || !app->hub_global_tabs) return;
	bool emb = is_hub_embedded_page(app, page);
	gtk_widget_set_visible(app->hub_global_tabs, emb);
	if (app->hub_inner_tabs_row) gtk_widget_set_visible(app->hub_inner_tabs_row, FALSE);
	if (!emb) return;
	for (int i = 0; i < 4; i++) {
		if (!app->hub_g_tab_btns[i]) continue;
		if (page == ISLAND_SINGLE_HUB && app->hub_active_tab == i)
			gtk_widget_add_css_class(app->hub_g_tab_btns[i], "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_tab_btns[i], "hub-tab-active");
	}
	if (app->hub_g_conn_btn) {
		if (page == ISLAND_NETWORK || page == ISLAND_BLUETOOTH)
			gtk_widget_add_css_class(app->hub_g_conn_btn, "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_conn_btn, "hub-tab-active");
	}
	if (app->hub_g_vol_btn) {
		if (page == ISLAND_AUDIO)
			gtk_widget_add_css_class(app->hub_g_vol_btn, "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_vol_btn, "hub-tab-active");
	}
	if (app->hub_g_win_btn) {
		if (page == ISLAND_WINDOWS)
			gtk_widget_add_css_class(app->hub_g_win_btn, "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_win_btn, "hub-tab-active");
	}
	if (app->hub_g_wp_btn) {
		if (page == ISLAND_WALLPAPER)
			gtk_widget_add_css_class(app->hub_g_wp_btn, "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_wp_btn, "hub-tab-active");
	}
	if (app->hub_g_set_btn) {
		if (page == ISLAND_HOME)
			gtk_widget_add_css_class(app->hub_g_set_btn, "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_set_btn, "hub-tab-active");
	}
	if (app->hub_g_pwr_btn) {
		if (page == ISLAND_POWER)
			gtk_widget_add_css_class(app->hub_g_pwr_btn, "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_pwr_btn, "hub-tab-active");
	}
}

static void show_island(struct bar_app *app, enum island_page page, GtkWidget *anchor_pill) {
	if (!app->island_win) return;
	hide_menu(app);

	int win_w = gtk_widget_get_width(app->bar_win);
	if (win_w < 640) win_w = 1280;
	double screen_w = (double)(win_w + 20);

	double tw = 340.0, th = 300.0;
	get_island_page_dims(page, &tw, &th);
	if (page == ISLAND_CLOCK && app->bar_style != 2) {
		tw = 560.0;
		th = 272.0;
	} else if (is_hub_embedded_page(app, page)) {
		tw = 760.0;
		th = 460.0;
	}
	if (tw > screen_w - 24.0) tw = screen_w - 24.0;
	sync_hub_global_tabs(app, page);

	double acx = (app->bar_style == 1) ? (screen_w * 0.5)
		: (anchor_pill ? get_pill_center_x(app, anchor_pill) : (screen_w * 0.5));
	app->isl_anchor_cx = acx;

	double tx = clamp_d(acx - tw * 0.5, 12.0, screen_w - tw - 12.0);
	double ty = 6.0;
	if (page == ISLAND_LAUNCHER || page == ISLAND_WALLPAPER) {
		int oh = (app->out_h > 0) ? (app->out_h - 50) : 670;
		tx = clamp_d((screen_w - tw) * 0.5, 12.0, screen_w - tw - 12.0);
		ty = clamp_d(((double)oh - th) * 0.42, 12.0, (double)oh - th - 12.0);
	} else if (page == ISLAND_POWER) {
		tx = clamp_d((screen_w - tw) * 0.5, 12.0, screen_w - tw - 12.0);
		ty = 6.0;
	} else if (page == ISLAND_SINGLE_HUB || app->bar_style == 1) {
		tx = clamp_d((screen_w - tw) * 0.5, 12.0, screen_w - tw - 12.0);
		ty = 6.0;
	}

	bool was_hidden = (app->island_phase == ANIM_HIDDEN);
	app->island_page = page;
	app->island_phase = ANIM_OPENING;
	app->isl_tx = tx;
	app->isl_ty = ty;
	app->isl_tw = tw;
	app->isl_th = th;
	app->isl_cw = tw;
	app->isl_ch = th;
	app->isl_tr = 26.0;

	if (was_hidden) {
		app->isl_x = clamp_d(acx - 72.0, 12.0, screen_w - 156.0);
		app->isl_y = 2.0;
		app->isl_w = 144.0;
		app->isl_h = 34.0;
		app->isl_r = 17.0;
		app->isl_alpha = 0.20;
		app->isl_vx = app->isl_vy = app->isl_vw = app->isl_vh = 0.0;
	}

	gtk_stack_set_transition_duration(GTK_STACK(app->island_stack), was_hidden ? 0 : 105);
	gtk_stack_set_visible_child_name(GTK_STACK(app->island_stack), island_page_name(page));

	if (page == ISLAND_LAUNCHER) {
		if (gtk_editable_get_text(GTK_EDITABLE(app->search_entry))[0] != '\0') {
			gtk_editable_set_text(GTK_EDITABLE(app->search_entry), "");
		}
	} else if (page == ISLAND_WALLPAPER) {
		if (app->wp_search_entry &&
				gtk_editable_get_text(GTK_EDITABLE(app->wp_search_entry))[0] != '\0') {
			gtk_editable_set_text(GTK_EDITABLE(app->wp_search_entry), "");
		}
		if (!app->wp_loaded) {
			populate_wallpaper_grid(app);
		}
	} else if (page == ISLAND_NETWORK || page == ISLAND_BLUETOOTH) {
		sync_conn_tab_ui(app, page == ISLAND_BLUETOOTH);
		if (app->conn_wifi_hub_area) {
			if (app->conn_wifi_tick_id == 0) {
				app->conn_wifi_tick_id = gtk_widget_add_tick_callback(
					app->conn_wifi_hub_area, on_conn_float_tick, app, NULL);
			}
			gtk_widget_queue_draw(app->conn_wifi_hub_area);
		}
		if (app->conn_bt_hub_area) {
			if (app->conn_bt_tick_id == 0) {
				app->conn_bt_tick_id = gtk_widget_add_tick_callback(
					app->conn_bt_hub_area, on_conn_float_tick, app, NULL);
			}
			gtk_widget_queue_draw(app->conn_bt_hub_area);
		}
		refresh_network_bt_page(app, false);
	} else if (page == ISLAND_AUDIO) {
		refresh_audio_page(app);
	} else if (page == ISLAND_MEDIA || page == ISLAND_SINGLE_HUB) {
		if (page == ISLAND_SINGLE_HUB) {
			poll_ext_telemetry(app);
			fetch_weather_async(app, false);
			if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
			if (app->hub_perf_area) gtk_widget_queue_draw(app->hub_perf_area);
			if (app->hub_weather_area) gtk_widget_queue_draw(app->hub_weather_area);
		}
		start_media_eq_capture(app);
		if (page == ISLAND_SINGLE_HUB) {
			if (app->hub_stack && app->hub_anim_tick == 0) {
				app->eq_last_us = 0;
				app->hub_anim_tick = gtk_widget_add_tick_callback(
					app->hub_stack, on_media_eq_tick, app, NULL);
			}
		} else if (app->media_eq_area && app->eq_tick_id == 0) {
			app->eq_last_us = 0;
			app->eq_tick_id = gtk_widget_add_tick_callback(
				app->media_eq_area, on_media_eq_tick, app, NULL);
		}
	} else {
		if (!app->media_playing) stop_media_eq_capture(app);
	}
	if (page == ISLAND_WINDOWS) {
		rebuild_usage_list(app);
	}
	if (page == ISLAND_HOME) {
		sync_style_selector_ui(app);
		sync_disp_preset_ui(app);
		if (app->home_back_btn) {
			gtk_widget_set_visible(app->home_back_btn, FALSE);
		}
	}
	if (page == ISLAND_CLOCK || page == ISLAND_HOME) {
		if (page == ISLAND_CLOCK) {
			time_t now_c = time(NULL);
			struct tm tm_c;
			localtime_r(&now_c, &tm_c);
			app->cal_year = tm_c.tm_year + 1900;
			app->cal_month = tm_c.tm_mon;
			fetch_weather_async(app, false);
			if (app->clock_tank_area) {
				gtk_widget_queue_draw(app->clock_tank_area);
			}
		} else {
			poll_sys_telemetry(app);
			poll_ext_telemetry(app);
		}
		time_t now = time(NULL);
		struct tm tm_now;
		localtime_r(&now, &tm_now);
		char buf[64];
		if (app->clock_hero_lbl) {
			strftime(buf, sizeof(buf), "%H:%M:%S", &tm_now);
			gtk_label_set_text(GTK_LABEL(app->clock_hero_lbl), buf);
		}
		if (app->clock_date_lbl) {
			const char *loc = getenv("LC_ALL");
			if (!loc || !loc[0]) loc = getenv("LANG");
			strftime(buf, sizeof(buf), (loc && strncmp(loc, "zh", 2) == 0) ? "%m月%d日 · 星期%a" : "%b %d · %a", &tm_now);
			gtk_label_set_text(GTK_LABEL(app->clock_date_lbl), buf);
		}
	}

	tiny_morph_bin_invalidate_cache(app->island_card,
		was_hidden && !(page == ISLAND_CLOCK && app->bar_style == 2) &&
		page != ISLAND_NETWORK && page != ISLAND_BLUETOOTH &&
		page != ISLAND_SINGLE_HUB);
	sync_island_widgets(app);
	gtk_widget_set_visible(app->island_win, TRUE);
	gtk_window_present(GTK_WINDOW(app->island_win));
	if (page == ISLAND_LAUNCHER) {
		gtk_widget_grab_focus(app->search_entry);
	} else if (page == ISLAND_WALLPAPER && app->wp_search_entry) {
		gtk_widget_grab_focus(app->wp_search_entry);
	}

	if (app->isl_tick_id == 0) {
		GdkFrameClock *fc = gtk_widget_get_frame_clock(app->island_win);
		app->isl_last_us = fc ? gdk_frame_clock_get_frame_time(fc) : 0;
		app->isl_tick_id = gtk_widget_add_tick_callback(
			app->island_win, on_island_tick, app, NULL);
	}
}

static void toggle_island(struct bar_app *app, enum island_page page, GtkWidget *anchor_pill) {
	if ((app->island_phase == ANIM_OPEN || app->island_phase == ANIM_OPENING) &&
			app->island_page == page) {
		hide_island(app);
	} else {
		show_island(app, page, anchor_pill);
	}
}

/* --- Win11-Inspired Material You Desktop Right-Click Menu --- */

static void on_menu_bg_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	draw_m3_surface_card(cr, &app->m3, 0.0, 0.0, (double)width, (double)height,
		16.0, app->menu_alpha, true);
}

static void sync_menu_widgets(struct bar_app *app) {
	double sw = app->menu_w * app->menu_scale;
	double sh = app->menu_h * app->menu_scale;
	int mx = (int)lround(app->menu_x + (app->menu_w - sw) * 0.5);
	int my = (int)lround(app->menu_y);
	int mw = (int)lround(sw);
	int mh = (int)lround(sh);
	if (mw < 40) mw = 40;
	if (mh < 40) mh = 40;

	if (app->menu_bg_area && gtk_widget_get_visible(app->menu_bg_area)) {
		gtk_widget_set_visible(app->menu_bg_area, FALSE);
	}
	tiny_morph_bin_set_bg(app->menu_card, app->m3.surface_container, 0.97 * app->menu_alpha);
	if (app->menu_stack) {
		bool anim_phase = (app->menu_phase == ANIM_OPENING || app->menu_phase == ANIM_CLOSING);
		tiny_morph_bin_set_node_cache(app->menu_card,
			anim_phase && !gtk_stack_get_transition_running(GTK_STACK(app->menu_stack)));
	}
	gtk_fixed_move(GTK_FIXED(app->menu_fixed), app->menu_card, (double)mx, (double)my);
	tiny_morph_bin_update(app->menu_card, mw, mh,
		(int)lround(app->menu_tw), (int)lround(app->menu_th), 16.0, app->menu_alpha);

	if (app->menu_phase != ANIM_CLOSING) {
		update_surface_input_rect(app->menu_win, mx, my, mw, mh);
	} else {
		update_surface_input_rect(app->menu_win, 0, 0, 0, 0);
	}
}

static gboolean on_menu_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	gint64 nom_us = bar_nom_dt_us(app);
	gint64 dt_us = (app->menu_last_us > 0) ? (now_us - app->menu_last_us) : nom_us;
	if (dt_us <= 0 || dt_us > nom_us * 3) dt_us = nom_us;
	if (dt_us > 33333) dt_us = 33333;
	app->menu_last_us = now_us;
	double dt = (double)dt_us / 1000000.0;

	double target_s = (app->menu_phase == ANIM_CLOSING) ? 0.88 : 1.0;
	double target_a = (app->menu_phase == ANIM_CLOSING) ? 0.0 : 1.0;
	double k = (app->menu_phase == ANIM_CLOSING) ? 420.0 : 340.0;
	double d = (app->menu_phase == ANIM_CLOSING) ? 40.0 : 32.0;

	spring_step(&app->menu_scale, &app->menu_vscale, target_s, k, d, dt);
	spring_step(&app->menu_w, &app->menu_vw, app->menu_tw, k, d, dt);
	spring_step(&app->menu_h, &app->menu_vh, app->menu_th, k, d, dt);
	app->menu_scale = clamp_d(app->menu_scale, 0.78, 1.02);
	app->menu_alpha = lerp_d(app->menu_alpha, target_a, 1.0 - exp(-22.0 * dt));
	app->menu_x = lerp_d(app->menu_x, app->menu_tx, 1.0 - exp(-24.0 * dt));
	app->menu_y = lerp_d(app->menu_y, app->menu_ty, 1.0 - exp(-24.0 * dt));

	sync_menu_widgets(app);

	bool settled = fabs(app->menu_scale - target_s) < 0.004 &&
		fabs(app->menu_w - app->menu_tw) < 0.5 &&
		fabs(app->menu_h - app->menu_th) < 0.5 &&
		fabs(app->menu_alpha - target_a) < 0.02;
	if (settled) {
		app->menu_scale = target_s;
		app->menu_w = app->menu_tw;
		app->menu_h = app->menu_th;
		app->menu_alpha = target_a;
		app->menu_vscale = app->menu_vw = app->menu_vh = 0.0;
		app->menu_last_us = 0;
		app->menu_tick_id = 0;
		if (app->menu_phase == ANIM_CLOSING) {
			app->menu_phase = ANIM_HIDDEN;
			sync_menu_widgets(app);
			gtk_widget_set_visible(app->menu_win, FALSE);
			ipc_send(app, "RESTORE_FOCUS\n");
		} else {
			app->menu_phase = ANIM_OPEN;
			sync_menu_widgets(app);
		}
		return G_SOURCE_REMOVE;
	}
	(void)widget;
	return G_SOURCE_CONTINUE;
}

static void ensure_menu_tick(struct bar_app *app) {
	if (app->menu_tick_id == 0 && app->menu_win) {
		GdkFrameClock *fc = gtk_widget_get_frame_clock(app->menu_win);
		app->menu_last_us = fc ? gdk_frame_clock_get_frame_time(fc) : 0;
		app->menu_tick_id = gtk_widget_add_tick_callback(
			app->menu_win, on_menu_tick, app, NULL);
	}
}

static void hide_menu(struct bar_app *app) {
	if (!app->menu_win || app->menu_phase == ANIM_HIDDEN ||
			app->menu_phase == ANIM_CLOSING) {
		return;
	}
	app->menu_phase = ANIM_CLOSING;
	ensure_menu_tick(app);
}

#define TR(zh, en) (is_zh_locale() ? (zh) : (en))

static bool is_zh_locale(void) {
	static int cached = -1;
	if (cached < 0) {
		const char *loc = g_getenv("LC_ALL");
		if (!loc || !loc[0]) loc = g_getenv("LC_MESSAGES");
		if (!loc || !loc[0]) loc = g_getenv("LANG");
		cached = (loc && g_str_has_prefix(loc, "zh")) ? 1 : 0;
	}
	return cached == 1;
}

static int clamp_int(int v, int lo, int hi) {
	return (v < lo) ? lo : (v > hi ? hi : v);
}

static void sync_display_controls(struct bar_app *app) {
	int cur_w = (app->out_w > 0) ? app->out_w : 1280;
	int cur_h = (app->out_h > 0) ? app->out_h : 720;
	int cur_hz = (int)lround((double)app->out_mhz / 1000.0);
	if (cur_hz <= 0) cur_hz = 60;

	if (app->menu_out_badge) {
		char bbuf[128];
		snprintf(bbuf, sizeof(bbuf), "%d×%d · %dHz", cur_w, cur_h, cur_hz);
		gtk_label_set_text(GTK_LABEL(app->menu_out_badge), bbuf);
	}

	if (app->menu_w_spin) {
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_w_spin),
			(double)clamp_int(cur_w, DISP_MIN_W, DISP_MAX_W));
	}
	if (app->menu_h_spin) {
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_h_spin),
			(double)clamp_int(cur_h, DISP_MIN_H, DISP_MAX_H));
	}
	int clamped_hz = clamp_int(cur_hz, DISP_MIN_HZ, DISP_MAX_HZ);
	if (app->menu_hz_spin) {
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_hz_spin), (double)clamped_hz);
	}
	app->disp_sel_w = cur_w;
	app->disp_sel_h = cur_h;
	app->disp_sel_hz = clamped_hz;
	if (app->disp_hz_scale) {
		gtk_range_set_value(GTK_RANGE(app->disp_hz_scale), (double)clamped_hz);
	}
	if (app->disp_cur_lbl) {
		char cb[96];
		snprintf(cb, sizeof(cb), "%s %d × %d @ %dHz", TR("当前：", "Current:"), cur_w, cur_h, cur_hz);
		gtk_label_set_text(GTK_LABEL(app->disp_cur_lbl), cb);
	}
	sync_disp_preset_ui(app);
}

static void apply_custom_display_mode(struct bar_app *app) {
	if (!app->menu_w_spin || !app->menu_h_spin || !app->menu_hz_spin) return;
	gtk_spin_button_update(GTK_SPIN_BUTTON(app->menu_w_spin));
	gtk_spin_button_update(GTK_SPIN_BUTTON(app->menu_h_spin));
	gtk_spin_button_update(GTK_SPIN_BUTTON(app->menu_hz_spin));

	int w = clamp_int(gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(app->menu_w_spin)),
		DISP_MIN_W, DISP_MAX_W);
	int h = clamp_int(gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(app->menu_h_spin)),
		DISP_MIN_H, DISP_MAX_H);
	int hz = clamp_int(gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(app->menu_hz_spin)),
		DISP_MIN_HZ, DISP_MAX_HZ);

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_w_spin), (double)w);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_h_spin), (double)h);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_hz_spin), (double)hz);

	char msg[64];
	snprintf(msg, sizeof(msg), "SET_OUTPUT %d %d %d\n", w, h, hz * 1000);
	ipc_send(app, msg);
}

static void on_disp_apply_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	apply_custom_display_mode(user_data);
}

static void on_disp_spin_activate(GtkSpinButton *spin, gpointer user_data) {
	(void)spin;
	apply_custom_display_mode(user_data);
}

static void on_theme_moon_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (!app->is_light_theme) return;
	app->is_light_theme = false;
	start_theme_transition(app, false);
}

static void on_theme_sun_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (app->is_light_theme) return;
	app->is_light_theme = true;
	start_theme_transition(app, false);
}

static void __attribute__((unused)) show_desktop_menu(struct bar_app *app, int cx, int cy) {
	if (!app->menu_win) return;
	hide_island(app);

	int bw = gtk_widget_get_width(app->bar_win);
	int ow = (app->out_w > 0) ? app->out_w : (bw > 600 ? bw + 20 : 1280);
	int oh = (app->out_h > 0) ? (app->out_h - 50) : 670;
	double mw = 216.0;
	double mh = 192.0;

	double tx = clamp_d((double)cx, 10.0, (double)ow - mw - 12.0);
	double ty = clamp_d((double)cy, 8.0, (double)oh - mh - 12.0);

	gtk_stack_set_transition_type(GTK_STACK(app->menu_stack), GTK_STACK_TRANSITION_TYPE_NONE);
	gtk_stack_set_visible_child_name(GTK_STACK(app->menu_stack), "main");
	gtk_stack_set_transition_type(GTK_STACK(app->menu_stack),
		GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
	sync_display_controls(app);

	app->menu_phase = ANIM_OPENING;
	app->menu_tx = tx;
	app->menu_ty = ty;
	app->menu_tw = mw;
	app->menu_th = mh;
	app->menu_x = tx;
	app->menu_y = ty;
	app->menu_w = mw;
	app->menu_h = mh;
	app->menu_scale = 0.88;
	app->menu_alpha = 0.05;
	app->menu_vscale = app->menu_vw = app->menu_vh = 0.0;

	sync_menu_widgets(app);
	gtk_widget_set_visible(app->menu_win, TRUE);
	gtk_window_present(GTK_WINDOW(app->menu_win));
	gtk_window_set_focus(GTK_WINDOW(app->menu_win), NULL);
	ensure_menu_tick(app);
}

/* --- Action Handlers --- */

static void on_win_pill_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *id = g_object_get_data(G_OBJECT(btn), "win-id");
	if (!id) return;
	char *cmd = g_strdup_printf("FOCUS %s\n", id);
	ipc_send(app, cmd);
	g_free(cmd);
	ipc_send(app, "SPAWN_PENDING\n");
	hide_island(app);
}

static void on_win_close_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *id = g_object_get_data(G_OBJECT(btn), "win-id");
	if (!id) return;
	char *cmd = g_strdup_printf("CLOSE %s\n", id);
	ipc_send(app, cmd);
	g_free(cmd);
}

static void toggle_draw_pad(struct bar_app *app);

static GtkWidget *make_app_icon_widget(struct bar_app *app, const char *app_id,
		const char *title, int px) {
	char *aid_l = g_ascii_strdown(app_id ? app_id : "", -1);
	char *ttl_l = g_ascii_strdown(title ? title : "", -1);

	if (strstr(aid_l, "kasumi-files") || strstr(aid_l, "tinyniri.files") ||
			strstr(ttl_l, "tiny files")) {
		g_free(aid_l);
		g_free(ttl_l);
		return make_vector_icon_ex(app, NULL, SVG_FOLDER, px, ICON_PRIMARY, false);
	}

	GIcon *matched = NULL;
	GList *all_apps = g_app_info_get_all();
	for (GList *l = all_apps; l != NULL && !matched; l = l->next) {
		GAppInfo *info = G_APP_INFO(l->data);
		const char *did = g_app_info_get_id(info);
		const char *exec = g_app_info_get_executable(info);
		const char *wm = G_IS_DESKTOP_APP_INFO(info)
			? g_desktop_app_info_get_startup_wm_class(G_DESKTOP_APP_INFO(info)) : NULL;
		const char *dname = g_app_info_get_display_name(info);
		char *did_l = did ? g_ascii_strdown(did, -1) : NULL;
		if (did_l && g_str_has_suffix(did_l, ".desktop")) {
			did_l[strlen(did_l) - 8] = '\0';
		}
		char *exec_b = exec ? g_path_get_basename(exec) : NULL;
		char *exec_l = exec_b ? g_ascii_strdown(exec_b, -1) : NULL;
		char *wm_l = wm ? g_ascii_strdown(wm, -1) : NULL;
		char *dn_l = dname ? g_ascii_strdown(dname, -1) : NULL;

		bool hit = false;
		if (aid_l[0]) {
			if ((did_l && strcmp(did_l, aid_l) == 0) ||
					(wm_l && strcmp(wm_l, aid_l) == 0) ||
					(exec_l && strcmp(exec_l, aid_l) == 0) ||
					(did_l && strstr(did_l, aid_l)) ||
					(dn_l && strcmp(dn_l, aid_l) == 0)) {
				hit = true;
			}
		}
		if (!hit && ttl_l[0] && dn_l && dn_l[0] && strstr(ttl_l, dn_l)) {
			hit = true;
		}
		if (hit) {
			GIcon *gi = g_app_info_get_icon(info);
			if (gi) matched = g_object_ref(gi);
		}
		g_free(did_l);
		g_free(exec_b);
		g_free(exec_l);
		g_free(wm_l);
		g_free(dn_l);
	}
	g_list_free_full(all_apps, g_object_unref);

	GtkWidget *img = NULL;
	if (matched) {
		img = gtk_image_new_from_gicon(matched);
		g_object_unref(matched);
	} else {
		GdkDisplay *disp = gdk_display_get_default();
		GtkIconTheme *theme = disp ? gtk_icon_theme_get_for_display(disp) : NULL;
		if (theme && aid_l[0] && gtk_icon_theme_has_icon(theme, aid_l)) {
			img = gtk_image_new_from_icon_name(aid_l);
		} else {
			img = gtk_image_new_from_icon_name("application-x-executable");
		}
	}
	gtk_image_set_pixel_size(GTK_IMAGE(img), px);
	g_free(aid_l);
	g_free(ttl_l);
	return img;
}

static void on_dock_app_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *id = g_object_get_data(G_OBJECT(btn), "win-id");
	if (!id) return;
	char *cmd = g_strdup_printf("FOCUS %s\n", id);
	ipc_send(app, cmd);
	g_free(cmd);
	if (app->draw_open) toggle_draw_pad(app);
}

static void rebuild_dock_icons(struct bar_app *app);

static void rebuild_running_pills(struct bar_app *app) {
	if (!app->running_box && !app->draw_apps_flow && !app->dock_pins_box) return;
	GString *sig = g_string_new("");
	if (app->pending_wins) {
		for (guint i = 0; i < app->pending_wins->len; i++) {
			struct win_entry *w = g_ptr_array_index(app->pending_wins, i);
			g_string_append_printf(sig, "%s:%d:%d:%s:%s|",
				w->id ? w->id : "", w->focused ? 1 : 0, w->ws,
				w->app_id ? w->app_id : "", w->title ? w->title : "");
		}
	}
	if (app->last_wins_sig && strcmp(app->last_wins_sig, sig->str) == 0) {
		g_string_free(sig, TRUE);
		return;
	}
	g_free(app->last_wins_sig);
	app->last_wins_sig = g_string_free(sig, FALSE);

	if (app->running_box) {
		GtkWidget *child;
		while ((child = gtk_widget_get_first_child(app->running_box)) != NULL) {
			gtk_box_remove(GTK_BOX(app->running_box), child);
		}
		if (!app->pending_wins || app->pending_wins->len == 0) {
			gtk_widget_set_visible(app->running_box, FALSE);
			if (app->running_scroll) gtk_widget_set_visible(app->running_scroll, FALSE);
		} else {
			gtk_widget_set_visible(app->running_box, TRUE);
			if (app->running_scroll) gtk_widget_set_visible(app->running_scroll, TRUE);
			for (guint i = 0; i < app->pending_wins->len; i++) {
				struct win_entry *w = g_ptr_array_index(app->pending_wins, i);
				const char *display_title = (w->title && w->title[0]) ? w->title : "Window";
				char *pill_text = g_strdup_printf("%d · %s", w->ws, display_title);

				GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
				GtkWidget *btn = gtk_button_new_with_label(pill_text);
				g_free(pill_text);
				GtkWidget *lbl = gtk_button_get_child(GTK_BUTTON(btn));
				if (GTK_IS_LABEL(lbl)) {
					gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
					gtk_label_set_max_width_chars(GTK_LABEL(lbl), 12);
				}
				gtk_widget_add_css_class(btn, "win-pill");
				if (w->focused) gtk_widget_add_css_class(btn, "win-pill-active");
				g_object_set_data_full(G_OBJECT(btn), "win-id", g_strdup(w->id), g_free);
				g_signal_connect(btn, "clicked", G_CALLBACK(on_win_pill_clicked), app);

				GtkWidget *xbtn = gtk_button_new_with_label("×");
				gtk_widget_add_css_class(xbtn, "win-pill");
				g_object_set_data_full(G_OBJECT(xbtn), "win-id", g_strdup(w->id), g_free);
				g_signal_connect(xbtn, "clicked", G_CALLBACK(on_win_close_clicked), app);

				gtk_box_append(GTK_BOX(wrap), btn);
				gtk_box_append(GTK_BOX(wrap), xbtn);
				gtk_box_append(GTK_BOX(app->running_box), wrap);
			}
		}
	}

	if (app->draw_apps_flow) {
		GtkWidget *child;
		while ((child = gtk_widget_get_first_child(app->draw_apps_flow)) != NULL) {
			gtk_flow_box_remove(GTK_FLOW_BOX(app->draw_apps_flow), child);
		}
		if (app->pending_wins) {
			for (guint i = 0; i < app->pending_wins->len; i++) {
				struct win_entry *w = g_ptr_array_index(app->pending_wins, i);
				GtkWidget *ov = gtk_overlay_new();
				gtk_widget_set_size_request(ov, 64, 64);

				GtkWidget *btn = gtk_button_new();
				gtk_widget_add_css_class(btn, "di-app-tile");
				if (w->focused) gtk_widget_add_css_class(btn, "di-app-tile-active");
				gtk_button_set_child(GTK_BUTTON(btn),
					make_app_icon_widget(app, w->app_id, w->title, 34));
				g_object_set_data_full(G_OBJECT(btn), "win-id", g_strdup(w->id), g_free);
				g_signal_connect(btn, "clicked", G_CALLBACK(on_dock_app_clicked), app);
				gtk_overlay_set_child(GTK_OVERLAY(ov), btn);

				GtkWidget *xbtn = gtk_button_new_with_label("×");
				gtk_widget_add_css_class(xbtn, "di-app-close");
				gtk_widget_set_halign(xbtn, GTK_ALIGN_END);
				gtk_widget_set_valign(xbtn, GTK_ALIGN_START);
				g_object_set_data_full(G_OBJECT(xbtn), "win-id", g_strdup(w->id), g_free);
				g_signal_connect(xbtn, "clicked", G_CALLBACK(on_win_close_clicked), app);
				gtk_overlay_add_overlay(GTK_OVERLAY(ov), xbtn);

				gtk_flow_box_append(GTK_FLOW_BOX(app->draw_apps_flow), ov);
			}
		}
	}
	if (app->dock_pins_box && app->dock_enabled) {
		rebuild_dock_icons(app);
	}
}

/* --- Bar Click Handlers (no black tooltips!) --- */

static void on_arch_hover_enter(GtkEventControllerMotion *ctrl, double x, double y,
		gpointer user_data) {
	(void)ctrl; (void)x; (void)y;
	struct bar_app *app = user_data;
	app->arch_hovered = true;
	if (app->arch_img) gtk_widget_queue_draw(app->arch_img);
}

static void on_arch_hover_leave(GtkEventControllerMotion *ctrl, gpointer user_data) {
	(void)ctrl;
	struct bar_app *app = user_data;
	app->arch_hovered = false;
	if (app->arch_img) gtk_widget_queue_draw(app->arch_img);
}

static void on_arch_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_LAUNCHER, GTK_WIDGET(btn));
}

static void on_bt_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_BLUETOOTH, GTK_WIDGET(btn));
}

static void on_media_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_MEDIA, GTK_WIDGET(btn));
}

static void on_clock_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_CLOCK, GTK_WIDGET(btn));
}

static void on_wifi_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_NETWORK, GTK_WIDGET(btn));
}

static void on_vol_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_AUDIO, GTK_WIDGET(btn));
}

static gboolean on_vol_scroll(GtkEventControllerScroll *ctrl,
		double dx, double dy, gpointer user_data) {
	(void)ctrl; (void)dx; (void)user_data;
	if (dy < 0) {
		const char *const argv[] = {
			"wpctl", "set-volume", "-l", "1.5", "@DEFAULT_AUDIO_SINK@", "5%+", NULL};
		run_fire_and_forget(argv);
	} else if (dy > 0) {
		const char *const argv[] = {
			"wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", "5%-", NULL};
		run_fire_and_forget(argv);
	}
	return TRUE;
}

static void on_ctrl_center_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_HOME, GTK_WIDGET(btn));
}

static void on_wp_top_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_WALLPAPER, GTK_WIDGET(btn));
}

static void on_draw_top_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_WINDOWS, GTK_WIDGET(btn));
}

static void on_power_clicked(GtkButton *btn, gpointer user_data) {
	toggle_island(user_data, ISLAND_POWER, GTK_WIDGET(btn));
}

/* --- Launcher Page --- */

static void spawn_tiny_files(void) {
	char exe_path[1024] = {0};
	ssize_t n = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
	if (n > 0) {
		exe_path[n] = '\0';
		char *dir = dirname(exe_path);
		char fpath[1280];
		snprintf(fpath, sizeof(fpath), "%s/kasumi-files", dir);
		if (access(fpath, X_OK) == 0) {
			const char *const argv[] = {fpath, NULL};
			run_fire_and_forget(argv);
			return;
		}
	}
	const char *const argv[] = {"kasumi-files", NULL};
	run_fire_and_forget(argv);
}

static void launch_flow_child(struct bar_app *app, GtkFlowBoxChild *child) {
	if (!child) return;
	if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(child), "is-kasumi-files")) == 1) {
		spawn_tiny_files();
		hide_island(app);
		return;
	}
	struct launcher_item *item = g_object_get_data(G_OBJECT(child), "launcher-item");
	if (!item || !item->app) return;

	bool launched = false;
	if (G_IS_DESKTOP_APP_INFO(item->app)) {
		GDesktopAppInfo *dinfo = G_DESKTOP_APP_INFO(item->app);
		const char *app_id = g_app_info_get_id(item->app);
		const char *cmdline = g_app_info_get_commandline(item->app);
		bool is_dbus_act = g_desktop_app_info_get_boolean(dinfo, "DBusActivatable");
		bool is_nautilus = (app_id && g_str_has_prefix(app_id, "org.gnome.Nautilus"));
		bool is_chrome = (app_id && (strstr(app_id, "Chrome") || strstr(app_id, "chrome") ||
			strstr(app_id, "chromium")));
		bool is_vscode = (app_id && (strstr(app_id, "VSCode") || strcmp(app_id, "code.desktop") == 0));
		bool is_wechat = (app_id && strstr(app_id, "wechat") != NULL);
		if ((is_dbus_act || is_nautilus || is_chrome || is_vscode || is_wechat) &&
				cmdline && cmdline[0]) {
			int argc = 0;
			char **argv = NULL;
			if (g_shell_parse_argv(cmdline, &argc, &argv, NULL) && argc > 0) {
				GPtrArray *clean = g_ptr_array_new();
				bool has_new_win = false;
				bool has_no_sandbox = false;
				bool has_user_data = false;
				bool has_ozone = false;
				for (int i = 0; i < argc; i++) {
					if (argv[i][0] == '%' && argv[i][1] != '\0' && argv[i][2] == '\0') {
						continue;
					}
					if (strcmp(argv[i], "--new-window") == 0) has_new_win = true;
					if (strcmp(argv[i], "--no-sandbox") == 0) has_no_sandbox = true;
					if (g_str_has_prefix(argv[i], "--user-data-dir")) has_user_data = true;
					if (g_str_has_prefix(argv[i], "--ozone-platform")) has_ozone = true;
					g_ptr_array_add(clean, argv[i]);
				}
				if (is_nautilus && !has_new_win) {
					g_ptr_array_add(clean, "--new-window");
				}
				char *root_data_arg = NULL;
				if (is_chrome || is_vscode) {
					if (!has_ozone) {
						g_ptr_array_add(clean, "--ozone-platform-hint=auto");
						g_ptr_array_add(clean, "--enable-wayland-ime");
					}
					if (geteuid() == 0) {
						if (!has_no_sandbox) g_ptr_array_add(clean, "--no-sandbox");
						if (!has_user_data) {
							const char *home = g_get_home_dir();
							root_data_arg = g_strdup_printf("--user-data-dir=%s/.config/%s",
								home ? home : "/root",
								is_vscode ? "vscode-root" : "google-chrome-root");
							g_ptr_array_add(clean, root_data_arg);
						}
					}
				}
				g_ptr_array_add(clean, NULL);
				char **child_env = NULL;
				if (is_wechat && !g_getenv("XDG_DOCUMENTS_DIR")) {
					const char *home = g_get_home_dir();
					char *docs = g_build_filename(home ? home : "/root", "Documents", NULL);
					g_mkdir_with_parents(docs, 0755);
					child_env = g_get_environ();
					child_env = g_environ_setenv(child_env, "XDG_DOCUMENTS_DIR", docs, TRUE);
					g_free(docs);
				}
				GError *serr = NULL;
				if (g_spawn_async(NULL, (char **)clean->pdata, child_env,
						G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL |
						G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, &serr)) {
					launched = true;
				} else {
					g_clear_error(&serr);
				}
				g_strfreev(child_env);
				g_free(root_data_arg);
				g_ptr_array_free(clean, TRUE);
				g_strfreev(argv);
			}
		}
	}

	if (!launched) {
		GdkAppLaunchContext *ctx = gdk_display_get_app_launch_context(gdk_display_get_default());
		GError *err = NULL;
		if (!g_app_info_launch(item->app, NULL, G_APP_LAUNCH_CONTEXT(ctx), &err)) {
			g_warning("Failed to launch %s: %s",
				g_app_info_get_display_name(item->app), err ? err->message : "unknown error");
			g_clear_error(&err);
		}
		if (ctx) g_object_unref(ctx);
	}
	ipc_send(app, "SPAWN_PENDING\n");
	hide_island(app);
}

static void on_flow_child_activated(GtkFlowBox *box, GtkFlowBoxChild *child, gpointer user_data) {
	(void)box;
	launch_flow_child(user_data, child);
}

static gboolean launcher_filter_func(GtkFlowBoxChild *child, gpointer user_data) {
	struct bar_app *app = user_data;
	struct launcher_item *item = g_object_get_data(G_OBJECT(child), "launcher-item");
	if (!item || !item->search_haystack) return FALSE;

	if (app->cat_filter && app->cat_filter[0]) {
		const char *cats = item->cats_lower ? item->cats_lower : "";
		if (strcmp(app->cat_filter, "dev") == 0) {
			if (!strstr(cats, "development") && !strstr(cats, "terminal") &&
					!strstr(cats, "system") && !strstr(item->search_haystack, "terminal") &&
					!strstr(item->search_haystack, "code")) {
				return FALSE;
			}
		} else if (strcmp(app->cat_filter, "net") == 0) {
			if (!strstr(cats, "network") && !strstr(cats, "audiovideo") &&
					!strstr(cats, "audio") && !strstr(cats, "video")) {
				return FALSE;
			}
		} else if (strcmp(app->cat_filter, "util") == 0) {
			if (!strstr(cats, "utility") && !strstr(cats, "settings") &&
					!strstr(cats, "office")) {
				return FALSE;
			}
		}
	}

	const char *query = gtk_editable_get_text(GTK_EDITABLE(app->search_entry));
	if (!query || query[0] == '\0') return TRUE;

	char *q_lower = g_utf8_strdown(query, -1);
	gboolean match = (strstr(item->search_haystack, q_lower) != NULL);
	g_free(q_lower);
	return match;
}

static void on_cat_chip_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *cat = g_object_get_data(G_OBJECT(btn), "cat-key");
	app->cat_filter = (cat && cat[0]) ? cat : NULL;
	for (int i = 0; i < 4; i++) {
		if (!app->cat_btns[i]) continue;
		if (app->cat_btns[i] == GTK_WIDGET(btn)) {
			gtk_widget_add_css_class(app->cat_btns[i], "di-chip-active");
		} else {
			gtk_widget_remove_css_class(app->cat_btns[i], "di-chip-active");
		}
	}
	gtk_flow_box_invalidate_filter(GTK_FLOW_BOX(app->flow_box));
}

static void on_search_changed(GtkEditable *entry, gpointer user_data) {
	(void)entry;
	struct bar_app *app = user_data;
	gtk_flow_box_invalidate_filter(GTK_FLOW_BOX(app->flow_box));
}

static void on_search_activate(GtkEntry *entry, gpointer user_data) {
	(void)entry;
	struct bar_app *app = user_data;
	for (int i = 0;; i++) {
		GtkFlowBoxChild *child = gtk_flow_box_get_child_at_index(
			GTK_FLOW_BOX(app->flow_box), i);
		if (!child) break;
		if (gtk_widget_get_child_visible(GTK_WIDGET(child)) &&
				launcher_filter_func(child, app)) {
			launch_flow_child(app, child);
			break;
		}
	}
}

static gboolean on_island_key_pressed(GtkEventControllerKey *ctrl,
		guint keyval, guint keycode, GdkModifierType state, gpointer user_data) {
	(void)ctrl; (void)keycode; (void)state;
	struct bar_app *app = user_data;
	if (keyval == GDK_KEY_Escape) {
		if (app && app->net_wifi_pw_box && gtk_widget_get_visible(app->net_wifi_pw_box)) {
			hide_wifi_pw_panel(app);
			return TRUE;
		}
		hide_island(app);
		return TRUE;
	}
	return FALSE;
}

static gboolean on_menu_key_pressed(GtkEventControllerKey *ctrl,
		guint keyval, guint keycode, GdkModifierType state, gpointer user_data) {
	(void)ctrl; (void)keycode; (void)state;
	if (keyval == GDK_KEY_Escape) {
		hide_menu(user_data);
		return TRUE;
	}
	return FALSE;
}

static gint compare_app_info(gconstpointer a, gconstpointer b) {
	GAppInfo *app_a = G_APP_INFO(*(GAppInfo **)a);
	GAppInfo *app_b = G_APP_INFO(*(GAppInfo **)b);
	const char *na = g_app_info_get_display_name(app_a);
	const char *nb = g_app_info_get_display_name(app_b);
	return g_utf8_collate(na ? na : "", nb ? nb : "");
}

static gboolean prewarm_launcher_icons_idle(gpointer user_data) {
	struct bar_app *app = user_data;
	if (!app->flow_box || !app->bar_win) {
		app->prewarm_id = 0;
		return G_SOURCE_REMOVE;
	}
	GdkDisplay *dpy = gtk_widget_get_display(app->bar_win);
	GtkIconTheme *theme = dpy ? gtk_icon_theme_get_for_display(dpy) : NULL;
	if (!theme) {
		app->prewarm_id = 0;
		return G_SOURCE_REMOVE;
	}
	int done = 0;
	while (done < 4 && app->prewarm_idx < 48) {
		GtkFlowBoxChild *child = gtk_flow_box_get_child_at_index(
			GTK_FLOW_BOX(app->flow_box), app->prewarm_idx);
		if (!child) {
			app->prewarm_id = 0;
			return G_SOURCE_REMOVE;
		}
		app->prewarm_idx++;
		struct launcher_item *item = g_object_get_data(G_OBJECT(child), "launcher-item");
		if (item && item->app) {
			GIcon *gicon = g_app_info_get_icon(item->app);
			GtkIconPaintable *pt = gicon
				? gtk_icon_theme_lookup_by_gicon(theme, gicon, 38, 1, GTK_TEXT_DIR_NONE, 0)
				: gtk_icon_theme_lookup_icon(theme, "application-x-executable", NULL, 38, 1, GTK_TEXT_DIR_NONE, 0);
			if (pt) {
				GtkSnapshot *snap = gtk_snapshot_new();
				gdk_paintable_snapshot(GDK_PAINTABLE(pt), snap, 38.0, 38.0);
				GskRenderNode *node = gtk_snapshot_free_to_node(snap);
				if (node) gsk_render_node_unref(node);
				g_object_unref(pt);
			}
		}
		done++;
	}
	if (app->prewarm_idx >= 48) {
		app->prewarm_id = 0;
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static void populate_launcher_apps(struct bar_app *app) {
	{
		GtkWidget *tile = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
		gtk_widget_set_size_request(tile, -1, 30);
		gtk_widget_set_hexpand(tile, TRUE);
		gtk_widget_set_halign(tile, GTK_ALIGN_FILL);
		gtk_widget_set_valign(tile, GTK_ALIGN_CENTER);
		gtk_widget_add_css_class(tile, "app-tile");
		GtkWidget *ico = make_vector_icon(app, NULL, SVG_FOLDER, 20, ICON_PRIMARY);
		GtkWidget *lbl = gtk_label_new(TR("文件管理", "Files"));
		gtk_widget_set_halign(lbl, GTK_ALIGN_START);
		gtk_widget_set_hexpand(lbl, TRUE);
		gtk_widget_add_css_class(lbl, "app-title");
		gtk_box_append(GTK_BOX(tile), ico);
		gtk_box_append(GTK_BOX(tile), lbl);
		GtkWidget *flow_child = gtk_flow_box_child_new();
		gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(flow_child), tile);
		g_object_set_data(G_OBJECT(flow_child), "is-kasumi-files", GINT_TO_POINTER(1));
		struct launcher_item *item = g_new0(struct launcher_item, 1);
		item->search_haystack = g_strdup("文件管理 files kasumi-files nautilus explorer");
		item->cats_lower = g_strdup("system utility");
		g_object_set_data_full(G_OBJECT(flow_child), "launcher-item", item, free_launcher_item);
		gtk_flow_box_append(GTK_FLOW_BOX(app->flow_box), flow_child);
	}

	GList *all_apps = g_app_info_get_all();
	GPtrArray *visible = g_ptr_array_new();
	for (GList *l = all_apps; l != NULL; l = l->next) {
		GAppInfo *info = G_APP_INFO(l->data);
		if (g_app_info_should_show(info)) {
			g_ptr_array_add(visible, g_object_ref(info));
		}
	}
	g_list_free_full(all_apps, g_object_unref);
	g_ptr_array_sort(visible, compare_app_info);

	for (guint i = 0; i < visible->len; i++) {
		GAppInfo *info = g_ptr_array_index(visible, i);
		const char *name = g_app_info_get_display_name(info);
		const char *exec = g_app_info_get_executable(info);
		const char *desc = g_app_info_get_description(info);
		const char *cats = G_IS_DESKTOP_APP_INFO(info)
			? g_desktop_app_info_get_categories(G_DESKTOP_APP_INFO(info)) : NULL;

		GtkWidget *tile = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
		gtk_widget_set_size_request(tile, -1, 30);
		gtk_widget_set_hexpand(tile, TRUE);
		gtk_widget_set_halign(tile, GTK_ALIGN_FILL);
		gtk_widget_set_valign(tile, GTK_ALIGN_CENTER);
		gtk_widget_add_css_class(tile, "app-tile");

		GIcon *gicon = g_app_info_get_icon(info);
		GtkWidget *img = gicon
			? gtk_image_new_from_gicon(gicon)
			: gtk_image_new_from_icon_name("application-x-executable");
		gtk_image_set_pixel_size(GTK_IMAGE(img), 20);

		GtkWidget *lbl = gtk_label_new(name ? name : "App");
		gtk_label_set_lines(GTK_LABEL(lbl), 1);
		gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
		gtk_widget_set_halign(lbl, GTK_ALIGN_START);
		gtk_widget_set_hexpand(lbl, TRUE);
		gtk_label_set_max_width_chars(GTK_LABEL(lbl), 12);
		gtk_widget_add_css_class(lbl, "app-tile-label");

		gtk_box_append(GTK_BOX(tile), img);
		gtk_box_append(GTK_BOX(tile), lbl);

		GtkWidget *flow_child = gtk_flow_box_child_new();
		gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(flow_child), tile);

		char *raw = g_strdup_printf("%s %s %s", name ? name : "", exec ? exec : "", desc ? desc : "");
		struct launcher_item *item = g_new0(struct launcher_item, 1);
		item->app = g_object_ref(info);
		item->search_haystack = g_utf8_strdown(raw, -1);
		item->cats_lower = cats ? g_utf8_strdown(cats, -1) : g_strdup("");
		g_free(raw);

		g_object_set_data_full(G_OBJECT(flow_child), "launcher-item", item, free_launcher_item);
		gtk_flow_box_append(GTK_FLOW_BOX(app->flow_box), flow_child);
	}
	g_ptr_array_free(visible, TRUE);
}

/* --- Network / Bluetooth / Audio Async --- */

static void set_wifi_status_msg(struct bar_app *app, const char *msg) {
	if (!app || !app->net_wifi_status_lbl) return;
	if (msg && msg[0]) {
		gtk_label_set_text(GTK_LABEL(app->net_wifi_status_lbl), msg);
		gtk_widget_set_visible(app->net_wifi_status_lbl, TRUE);
	} else {
		gtk_label_set_text(GTK_LABEL(app->net_wifi_status_lbl), "");
		gtk_widget_set_visible(app->net_wifi_status_lbl, FALSE);
	}
}

static void resize_island_for_wifi_pw(struct bar_app *app, bool expanded) {
	if (!app || app->island_page != ISLAND_NETWORK) return;
	if (app->island_phase == ANIM_HIDDEN || app->island_phase == ANIM_CLOSING) return;
	double target_h = expanded ? 430.0 : 335.0;
	if (fabs(app->isl_th - target_h) < 0.5) return;
	app->isl_th = target_h;
	app->isl_ch = target_h;
	tiny_morph_bin_invalidate_cache(app->island_card, false);
	if (app->isl_tick_id == 0 && app->island_win) {
		GdkFrameClock *fc = gtk_widget_get_frame_clock(app->island_win);
		app->isl_last_us = fc ? gdk_frame_clock_get_frame_time(fc) : 0;
		app->isl_tick_id = gtk_widget_add_tick_callback(
			app->island_win, on_island_tick, app, NULL);
	}
}

static void hide_wifi_pw_panel(struct bar_app *app) {
	if (!app) return;
	app->wifi_pending_ssid[0] = '\0';
	if (app->net_wifi_pw_entry) {
		gtk_editable_set_text(GTK_EDITABLE(app->net_wifi_pw_entry), "");
	}
	if (app->net_wifi_pw_btn) {
		gtk_widget_set_sensitive(app->net_wifi_pw_btn, TRUE);
	}
	if (app->net_wifi_pw_box && gtk_widget_get_visible(app->net_wifi_pw_box)) {
		gtk_widget_set_visible(app->net_wifi_pw_box, FALSE);
		resize_island_for_wifi_pw(app, false);
	}
}

static void show_wifi_pw_panel(struct bar_app *app, const char *ssid) {
	if (!app || !app->net_wifi_pw_box || !ssid || !ssid[0]) return;
	snprintf(app->wifi_pending_ssid, sizeof(app->wifi_pending_ssid), "%s", ssid);
	if (app->net_wifi_pw_title) {
		char title[192];
		snprintf(title, sizeof(title), "%s %s", TR("连接至", "Join"), ssid);
		gtk_label_set_text(GTK_LABEL(app->net_wifi_pw_title), title);
	}
	if (app->net_wifi_pw_entry) {
		gtk_editable_set_text(GTK_EDITABLE(app->net_wifi_pw_entry), "");
	}
	if (app->net_wifi_pw_btn) {
		gtk_widget_set_sensitive(app->net_wifi_pw_btn, TRUE);
	}
	gtk_widget_set_visible(app->net_wifi_pw_box, TRUE);
	resize_island_for_wifi_pw(app, true);
	if (app->island_win) gtk_window_present(GTK_WINDOW(app->island_win));
	if (app->net_wifi_pw_entry) gtk_widget_grab_focus(app->net_wifi_pw_entry);
}

static gboolean wifi_delayed_refresh_cb(gpointer user_data) {
	struct bar_app *app = user_data;
	if (!app) return G_SOURCE_REMOVE;
	if (app->detail_busy) return G_SOURCE_CONTINUE;
	refresh_network_bt_page(app, false);
	poll_async_status(app);
	return G_SOURCE_REMOVE;
}

struct wifi_action_ctx {
	struct bar_app *app;
	char ssid[128];
	bool is_disconnect;
	bool used_password;
	bool secured;
};

static void on_wifi_action_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct wifi_action_ctx *ctx = user_data;
	struct bar_app *app = ctx->app;
	app->wifi_conn_busy = false;
	if (app->net_wifi_pw_btn) gtk_widget_set_sensitive(app->net_wifi_pw_btn, TRUE);

	char *stdout_buf = NULL;
	char *stderr_buf = NULL;
	g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &stdout_buf, &stderr_buf, NULL);
	int status = g_subprocess_get_exit_status(G_SUBPROCESS(src));
	const char *out = stdout_buf ? stdout_buf : "";
	const char *err = stderr_buf ? stderr_buf : "";

	bool need_pw = (strstr(out, "__NEED_PASSWORD__") != NULL) ||
		(status != 0 && !ctx->is_disconnect && !ctx->used_password && (
			ctx->secured ||
			strstr(out, "Secrets were required") != NULL ||
			strstr(err, "Secrets were required") != NULL ||
			strstr(out, "No secrets") != NULL ||
			strstr(err, "No secrets") != NULL ||
			strstr(out, "802-11-wireless-security") != NULL ||
			strstr(err, "802-11-wireless-security") != NULL ||
			strstr(out, "password") != NULL ||
			strstr(err, "password") != NULL));

	if (need_pw) {
		set_wifi_status_msg(app, TR("请输入密码以连接", "Enter password to connect"));
		show_wifi_pw_panel(app, ctx->ssid);
	} else if (status == 0) {
		hide_wifi_pw_panel(app);
		char msg[192];
		snprintf(msg, sizeof(msg), "%s %s",
			ctx->is_disconnect ? TR("已断开", "Disconnected") : TR("已连接", "Connected to"),
			ctx->ssid);
		set_wifi_status_msg(app, msg);
		if (app->detail_busy) {
			g_timeout_add(200, wifi_delayed_refresh_cb, app);
		} else {
			refresh_network_bt_page(app, false);
			poll_async_status(app);
		}
	} else {
		bool bad_pw = (strstr(out, "Secrets") != NULL || strstr(err, "Secrets") != NULL ||
			strstr(out, "802-11-wireless-security") != NULL ||
			strstr(err, "802-11-wireless-security") != NULL);
		if (bad_pw && ctx->used_password) {
			set_wifi_status_msg(app, TR("密码错误或认证失败，请重试", "Wrong password, please retry"));
		} else {
			const char *raw = (err[0]) ? err : out;
			char clean[160] = {0};
			snprintf(clean, sizeof(clean), "%s", raw);
			char *nl = strchr(clean, '\n');
			if (nl) *nl = '\0';
			g_strstrip(clean);
			char msg[220];
			if (clean[0]) {
				snprintf(msg, sizeof(msg), "%s: %.120s", TR("连接失败", "Failed"), clean);
			} else {
				snprintf(msg, sizeof(msg), "%s", TR("连接失败，请检查信号或密码", "Connection failed"));
			}
			set_wifi_status_msg(app, msg);
		}
		if (ctx->used_password && app->net_wifi_pw_entry) {
			gtk_editable_select_region(GTK_EDITABLE(app->net_wifi_pw_entry), 0, -1);
			gtk_widget_grab_focus(app->net_wifi_pw_entry);
		}
	}

	g_free(stdout_buf);
	g_free(stderr_buf);
	g_free(ctx);
}

static void start_wifi_action(struct bar_app *app, const char *ssid,
		bool secured, bool in_use, const char *password) {
	if (!app || !ssid || !ssid[0] || app->wifi_conn_busy) return;

	const char *script = NULL;
	const char *arg2 = "";
	if (in_use) {
		script =
			"LC_ALL=C nmcli con down id \"$1\" 2>&1 || "
			"{ dev=$(LC_ALL=C nmcli -t -f DEVICE,TYPE dev 2>/dev/null | awk -F: '$2==\"wifi\"{print $1; exit}'); "
			"  [ -n \"$dev\" ] && LC_ALL=C nmcli dev disconnect \"$dev\" 2>&1; }";
	} else if (password && password[0]) {
		script =
			"LC_ALL=C nmcli con delete id \"$1\" >/dev/null 2>&1 || true; "
			"LC_ALL=C nmcli --wait 20 dev wifi connect \"$1\" password \"$2\" 2>&1";
		arg2 = password;
	} else {
		script =
			"if LC_ALL=C nmcli -t -f NAME,TYPE con show 2>/dev/null | grep -Fqx \"$1:802-11-wireless\"; then "
			"  LC_ALL=C nmcli --wait 12 con up id \"$1\" 2>&1; "
			"else "
			"  if [ \"$2\" = \"1\" ]; then echo '__NEED_PASSWORD__'; exit 2; fi; "
			"  LC_ALL=C nmcli --wait 15 dev wifi connect \"$1\" 2>&1; "
			"fi";
		arg2 = secured ? "1" : "0";
	}

	const char *const argv[] = {"/bin/sh", "-c", script, "_", ssid, arg2, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE, NULL);
	if (!proc) {
		set_wifi_status_msg(app, TR("无法调用 nmcli", "Failed to launch nmcli"));
		return;
	}

	app->wifi_conn_busy = true;
	if (app->net_wifi_pw_btn) gtk_widget_set_sensitive(app->net_wifi_pw_btn, FALSE);
	char msg[192];
	snprintf(msg, sizeof(msg), "%s %s…",
		in_use ? TR("正在断开", "Disconnecting") : TR("正在连接", "Connecting to"), ssid);
	set_wifi_status_msg(app, msg);

	struct wifi_action_ctx *ctx = g_new0(struct wifi_action_ctx, 1);
	ctx->app = app;
	snprintf(ctx->ssid, sizeof(ctx->ssid), "%s", ssid);
	ctx->is_disconnect = in_use;
	ctx->used_password = (password && password[0]);
	ctx->secured = secured;

	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_wifi_action_done, ctx);
	g_object_unref(proc);
}

static void on_wifi_pw_submit(GtkWidget *w, gpointer user_data) {
	(void)w;
	struct bar_app *app = user_data;
	if (!app || !app->wifi_pending_ssid[0] || !app->net_wifi_pw_entry) return;
	const char *pw = gtk_editable_get_text(GTK_EDITABLE(app->net_wifi_pw_entry));
	if (!pw || !pw[0]) {
		set_wifi_status_msg(app, TR("密码不能为空", "Password cannot be empty"));
		gtk_widget_grab_focus(app->net_wifi_pw_entry);
		return;
	}
	start_wifi_action(app, app->wifi_pending_ssid, true, false, pw);
}

static void on_wifi_pw_cancel(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	hide_wifi_pw_panel(app);
	set_wifi_status_msg(app, "");
}

static void on_wifi_ssid_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *ssid = g_object_get_data(G_OBJECT(btn), "ssid");
	if (!ssid || !ssid[0]) return;
	bool in_use = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "wifi-in-use")) != 0;
	bool secured = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "wifi-sec")) != 0;
	start_wifi_action(app, ssid, secured, in_use, NULL);
}

static void set_bt_status_msg(struct bar_app *app, const char *msg) {
	if (!app || !app->bt_status_lbl) return;
	if (msg && msg[0]) {
		gtk_label_set_text(GTK_LABEL(app->bt_status_lbl), msg);
		gtk_widget_set_visible(app->bt_status_lbl, TRUE);
	} else {
		gtk_label_set_text(GTK_LABEL(app->bt_status_lbl), "");
		gtk_widget_set_visible(app->bt_status_lbl, FALSE);
	}
}

struct bt_action_ctx {
	struct bar_app *app;
	char label[128];
	int kind; /* 0=connect, 1=disconnect, 2=pair+connect, 3=power, 4=scan */
	bool power_on;
};

static void on_bt_action_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bt_action_ctx *ctx = user_data;
	struct bar_app *app = ctx->app;
	app->bt_action_busy = false;

	char *stdout_buf = NULL;
	char *stderr_buf = NULL;
	g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &stdout_buf, &stderr_buf, NULL);
	int status = g_subprocess_get_exit_status(G_SUBPROCESS(src));
	const char *out = stdout_buf ? stdout_buf : "";
	const char *err = stderr_buf ? stderr_buf : "";

	if (ctx->kind == 4) {
		set_bt_status_msg(app, TR("扫描完成", "Scan complete"));
	} else if (ctx->kind == 3) {
		if (status == 0) {
			set_bt_status_msg(app, ctx->power_on ? TR("蓝牙已开启", "Bluetooth enabled") : TR("蓝牙已关闭", "Bluetooth disabled"));
		} else {
			set_bt_status_msg(app, TR("切换蓝牙电源失败", "Failed to toggle Bluetooth"));
		}
	} else if (status == 0 && strstr(out, "Failed to") == NULL && strstr(err, "Failed to") == NULL) {
		char msg[192];
		snprintf(msg, sizeof(msg), "%s %.120s",
			ctx->kind == 1 ? TR("已断开", "Disconnected") : TR("已连接", "Connected to"),
			ctx->label);
		set_bt_status_msg(app, msg);
	} else {
		const char *raw = (err[0]) ? err : out;
		char clean[160] = {0};
		snprintf(clean, sizeof(clean), "%s", raw);
		char *nl = strchr(clean, '\n');
		if (nl) *nl = '\0';
		g_strstrip(clean);
		char msg[220];
		if (clean[0]) {
			snprintf(msg, sizeof(msg), "%s: %.120s", TR("操作失败", "Failed"), clean);
		} else {
			snprintf(msg, sizeof(msg), "%s", TR("蓝牙连接失败，请确认设备处于可连接状态", "Bluetooth connection failed"));
		}
		set_bt_status_msg(app, msg);
	}

	if (app->detail_busy) {
		g_timeout_add(200, wifi_delayed_refresh_cb, app);
	} else {
		refresh_network_bt_page(app, false);
	}

	g_free(stdout_buf);
	g_free(stderr_buf);
	g_free(ctx);
}

static void start_bt_script(struct bar_app *app, const char *script, const char *arg1,
		const char *label, const char *busy_msg, int kind, bool power_on) {
	if (!app || app->bt_action_busy) return;
	const char *const argv[] = {"/bin/sh", "-c", script, "_", arg1 ? arg1 : "", NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE, NULL);
	if (!proc) {
		set_bt_status_msg(app, TR("无法调用 bluetoothctl", "Failed to launch bluetoothctl"));
		return;
	}
	app->bt_action_busy = true;
	set_bt_status_msg(app, busy_msg);

	struct bt_action_ctx *ctx = g_new0(struct bt_action_ctx, 1);
	ctx->app = app;
	snprintf(ctx->label, sizeof(ctx->label), "%s", label ? label : "");
	ctx->kind = kind;
	ctx->power_on = power_on;

	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_bt_action_done, ctx);
	g_object_unref(proc);
}

static void on_bt_dev_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *mac = g_object_get_data(G_OBJECT(btn), "bt-mac");
	const char *name = g_object_get_data(G_OBJECT(btn), "bt-name");
	bool is_conn = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "bt-conn")) != 0;
	bool is_paired = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "bt-paired")) != 0;
	if (!mac || !mac[0]) return;
	const char *disp = (name && name[0]) ? name : mac;

	char busy[192];
	if (is_conn) {
		snprintf(busy, sizeof(busy), "%s %.120s…", TR("正在断开", "Disconnecting"), disp);
		start_bt_script(app, "LC_ALL=C bluetoothctl disconnect \"$1\" 2>&1", mac, disp, busy, 1, false);
	} else if (is_paired) {
		snprintf(busy, sizeof(busy), "%s %.120s…", TR("正在连接", "Connecting to"), disp);
		start_bt_script(app, "LC_ALL=C bluetoothctl connect \"$1\" 2>&1", mac, disp, busy, 0, false);
	} else {
		snprintf(busy, sizeof(busy), "%s %.120s…", TR("正在配对并连接", "Pairing"), disp);
		start_bt_script(app,
			"LC_ALL=C bluetoothctl pair \"$1\" 2>&1 && "
			"LC_ALL=C bluetoothctl trust \"$1\" 2>&1 && "
			"LC_ALL=C bluetoothctl connect \"$1\" 2>&1",
			mac, disp, busy, 2, false);
	}
}

static void on_bt_scan_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	start_bt_script(app,
		"LC_ALL=C bluetoothctl --timeout 6 scan on >/dev/null 2>&1 || true",
		"", "", TR("正在扫描附近蓝牙设备 (6s)…", "Scanning Bluetooth devices (6s)…"), 4, false);
}

static void on_wifi_switch_toggled(GObject *obj, GParamSpec *pspec, gpointer user_data) {
	(void)pspec;
	struct bar_app *app = user_data;
	if (app->net_sw_updating) return;
	bool active = gtk_switch_get_active(GTK_SWITCH(obj));
	const char *const argv[] = {"nmcli", "radio", "wifi", active ? "on" : "off", NULL};
	run_fire_and_forget(argv);
	refresh_network_bt_page(app, active);
}

static void on_bt_switch_toggled(GObject *obj, GParamSpec *pspec, gpointer user_data) {
	(void)pspec;
	struct bar_app *app = user_data;
	if (app->bt_sw_updating) return;
	bool active = gtk_switch_get_active(GTK_SWITCH(obj));
	app->bt_connected = active;
	if (app->bt_btn) {
		gtk_widget_remove_css_class(app->bt_btn, "sb-pill-dim");
	}
	if (active) {
		start_bt_script(app,
			"rfkill unblock bluetooth >/dev/null 2>&1 || true; LC_ALL=C bluetoothctl power on 2>&1",
			"", "", TR("正在开启蓝牙…", "Enabling Bluetooth…"), 3, true);
	} else {
		start_bt_script(app,
			"LC_ALL=C bluetoothctl power off 2>&1",
			"", "", TR("正在关闭蓝牙…", "Disabling Bluetooth…"), 3, false);
	}
}

static void clear_box_children(GtkWidget *box) {
	if (!box) return;
	GtkWidget *c;
	while ((c = gtk_widget_get_first_child(box)) != NULL) {
		gtk_box_remove(GTK_BOX(box), c);
	}
}

static void on_net_bt_detail_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	app->detail_busy = false;
	char *out = NULL;
	if (!g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &out, NULL, NULL) || !out) {
		g_free(out);
		return;
	}

	char **sections = g_strsplit(out, "---SEC---\n", 5);
	if (sections[0]) {
		char **lines = g_strsplit(sections[0], "\n", 4);
		const char *iface_ip = (lines[0] && lines[0][0]) ? lines[0] : "--|--";
		char **parts = g_strsplit(iface_ip, "|", 2);
		if (app->net_status_lbl && parts[0]) {
			gtk_label_set_text(GTK_LABEL(app->net_status_lbl), parts[0]);
		}
		if (app->net_detail_lbl) {
			gtk_label_set_text(GTK_LABEL(app->net_detail_lbl),
				(parts[0] && parts[1] && parts[1][0]) ? parts[1] : "--");
		}
		g_strfreev(parts);

		if (lines[0] && lines[1]) {
			bool wifi_on = (strstr(lines[1], "enabled") != NULL);
			if (app->net_wifi_sw) {
				app->net_sw_updating = true;
				gtk_switch_set_active(GTK_SWITCH(app->net_wifi_sw), wifi_on);
				app->net_sw_updating = false;
			}
			if (app->net_wifi_detail_lbl) {
				gtk_label_set_text(GTK_LABEL(app->net_wifi_detail_lbl),
					wifi_on ? TR("已开启", "Enabled") : TR("已关闭", "Disabled"));
			}
		}
		g_strfreev(lines);
	}

	if (sections[0] && sections[1] && app->net_wifi_list) {
		clear_box_children(app->net_wifi_list);
		char **lines = g_strsplit(sections[1], "\n", 36);
		char seen_ssids[12][128];
		int added = 0;
		for (int i = 0; lines[i] != NULL && added < 12; i++) {
			if (!lines[i][0]) continue;
			/* Parse nmcli -t fields (IN-USE:SSID:SIGNAL:SECURITY) respecting \: escapes */
			char f[4][128];
			memset(f, 0, sizeof(f));
			int fi = 0, pos = 0;
			for (const char *p = lines[i]; *p && fi < 4; p++) {
				if (*p == '\\' && p[1] != '\0') {
					p++;
					if (pos < 127) f[fi][pos++] = *p;
				} else if (*p == ':' && fi < 3) {
					f[fi][pos] = '\0';
					fi++;
					pos = 0;
				} else {
					if (pos < 127) f[fi][pos++] = *p;
				}
			}
			f[fi < 4 ? fi : 3][pos < 128 ? pos : 127] = '\0';
			const char *ssid = f[1];
			if (!ssid[0]) continue;
			bool dup = false;
			for (int k = 0; k < added; k++) {
				if (strcmp(seen_ssids[k], ssid) == 0) { dup = true; break; }
			}
			if (dup) continue;
			snprintf(seen_ssids[added], sizeof(seen_ssids[added]), "%s", ssid);

			bool in_use = (strcmp(f[0], "*") == 0);
			const char *sig = f[2][0] ? f[2] : "--";
			bool secured = (f[3][0] != '\0' && strcmp(f[3], "--") != 0);
			if (in_use) {
				g_strlcpy(app->wifi_ssid_cur, ssid, sizeof(app->wifi_ssid_cur));
				app->wifi_sig = atoi(sig);
				g_strlcpy(app->wifi_sec, secured ? (f[3][0] ? f[3] : "WPA2") : TR("开放", "Open"), sizeof(app->wifi_sec));
				if (app->conn_wifi_hub_area) gtk_widget_queue_draw(app->conn_wifi_hub_area);
			}

			GtkWidget *row = gtk_button_new();
			gtk_widget_add_css_class(row, "di-row-btn");
			if (in_use) gtk_widget_add_css_class(row, "di-row-active");
			gtk_widget_set_cursor_from_name(row, "pointer");

			GtkWidget *rbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
			char left_txt[160];
			snprintf(left_txt, sizeof(left_txt), "%s%s", in_use ? "● " : "", ssid);
			GtkWidget *name_lbl = gtk_label_new(left_txt);
			gtk_widget_set_hexpand(name_lbl, TRUE);
			gtk_widget_set_halign(name_lbl, GTK_ALIGN_START);
			gtk_label_set_ellipsize(GTK_LABEL(name_lbl), PANGO_ELLIPSIZE_END);

			char right_txt[160];
			snprintf(right_txt, sizeof(right_txt), "%s%.16s%%", secured ? "🔒 " : "", sig);
			GtkWidget *sig_lbl = gtk_label_new(right_txt);
			gtk_widget_set_halign(sig_lbl, GTK_ALIGN_END);

			gtk_box_append(GTK_BOX(rbox), name_lbl);
			gtk_box_append(GTK_BOX(rbox), sig_lbl);
			gtk_button_set_child(GTK_BUTTON(row), rbox);

			g_object_set_data_full(G_OBJECT(row), "ssid", g_strdup(ssid), g_free);
			g_object_set_data(G_OBJECT(row), "wifi-in-use", GINT_TO_POINTER(in_use ? 1 : 0));
			g_object_set_data(G_OBJECT(row), "wifi-sec", GINT_TO_POINTER(secured ? 1 : 0));
			g_signal_connect(row, "clicked", G_CALLBACK(on_wifi_ssid_clicked), app);
			gtk_box_append(GTK_BOX(app->net_wifi_list), row);
			added++;
		}
		if (added == 0) {
			GtkWidget *empty = gtk_label_new("—");
			gtk_widget_add_css_class(empty, "di-subtitle");
			gtk_box_append(GTK_BOX(app->net_wifi_list), empty);
		}
		g_strfreev(lines);
	}

	if (sections[0] && sections[1] && sections[2]) {
		char **lines = g_strsplit(sections[2], "\n", 32);
		bool powered = (lines[0] && strstr(lines[0], "yes") != NULL);
		if (app->bt_sw) {
			app->bt_sw_updating = true;
			gtk_switch_set_active(GTK_SWITCH(app->bt_sw), powered);
			app->bt_sw_updating = false;
		}
		if (app->bt_detail_lbl) {
			gtk_label_set_text(GTK_LABEL(app->bt_detail_lbl),
				powered ? TR("已开启", "Enabled") : TR("已关闭", "Disabled"));
		}
		app->bt_connected = powered;
		if (app->conn_bt_hub_area) gtk_widget_queue_draw(app->conn_bt_hub_area);
		if (app->bt_btn) {
			gtk_widget_remove_css_class(app->bt_btn, "sb-pill-dim");
		}
		if (app->bt_list) {
			clear_box_children(app->bt_list);
			struct bt_row_item {
				char mac[48];
				char name[128];
				bool conn;
				bool paired;
			} items[24];
			int count = 0;
			for (int i = 1; lines[i] != NULL && count < 24; i++) {
				if (!lines[i][0]) continue;
				char **cols = g_strsplit(lines[i], "|", 4);
				if (cols[0] && cols[0][0] && cols[1] && cols[2]) {
					bool dup = false;
					for (int k = 0; k < count; k++) {
						if (strcmp(items[k].mac, cols[0]) == 0) { dup = true; break; }
					}
					if (!dup) {
						snprintf(items[count].mac, sizeof(items[count].mac), "%s", cols[0]);
						snprintf(items[count].name, sizeof(items[count].name), "%s",
							cols[1][0] ? cols[1] : cols[0]);
						items[count].conn = (strcmp(cols[2], "1") == 0);
						items[count].paired = (cols[3] && strcmp(cols[3], "1") == 0);
						if (items[count].conn) {
							g_strlcpy(app->bt_dev_cur, items[count].name, sizeof(app->bt_dev_cur));
							g_strlcpy(app->bt_mac, items[count].mac, sizeof(app->bt_mac));
						}
						count++;
					}
				}
				g_strfreev(cols);
			}
			/* Render order: connected -> paired -> discovered unpaired */
			int added = 0;
			for (int pass = 0; pass < 3; pass++) {
				for (int i = 0; i < count; i++) {
					int grp = items[i].conn ? 0 : (items[i].paired ? 1 : 2);
					if (grp != pass) continue;
					GtkWidget *row = gtk_button_new();
					gtk_widget_add_css_class(row, "di-row-btn");
					if (items[i].conn) gtk_widget_add_css_class(row, "di-row-active");
					gtk_widget_set_cursor_from_name(row, "pointer");

					GtkWidget *rbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
					char left_txt[160];
					snprintf(left_txt, sizeof(left_txt), "%s %s",
						items[i].conn ? "●" : (items[i].paired ? "○" : "+"),
						items[i].name);
					GtkWidget *name_lbl = gtk_label_new(left_txt);
					gtk_widget_set_hexpand(name_lbl, TRUE);
					gtk_widget_set_halign(name_lbl, GTK_ALIGN_START);
					gtk_label_set_ellipsize(GTK_LABEL(name_lbl), PANGO_ELLIPSIZE_END);

					const char *tag = items[i].conn
						? TR("已连接", "Connected")
						: (items[i].paired ? TR("已配对", "Paired") : TR("配对", "Pair"));
					GtkWidget *tag_lbl = gtk_label_new(tag);
					gtk_widget_set_halign(tag_lbl, GTK_ALIGN_END);

					gtk_box_append(GTK_BOX(rbox), name_lbl);
					gtk_box_append(GTK_BOX(rbox), tag_lbl);
					gtk_button_set_child(GTK_BUTTON(row), rbox);

					g_object_set_data_full(G_OBJECT(row), "bt-mac", g_strdup(items[i].mac), g_free);
					g_object_set_data_full(G_OBJECT(row), "bt-name", g_strdup(items[i].name), g_free);
					g_object_set_data(G_OBJECT(row), "bt-conn", GINT_TO_POINTER(items[i].conn ? 1 : 0));
					g_object_set_data(G_OBJECT(row), "bt-paired", GINT_TO_POINTER(items[i].paired ? 1 : 0));
					g_signal_connect(row, "clicked", G_CALLBACK(on_bt_dev_clicked), app);
					gtk_box_append(GTK_BOX(app->bt_list), row);
					added++;
				}
			}
			if (added == 0) {
				GtkWidget *empty = gtk_label_new(
					powered ? TR("暂无设备，点击右上角刷新扫描", "No devices, tap refresh to scan") : "—");
				gtk_widget_add_css_class(empty, "di-subtitle");
				gtk_box_append(GTK_BOX(app->bt_list), empty);
			}
		}
		g_strfreev(lines);
	}

	g_strfreev(sections);
	g_free(out);
}

static void refresh_network_bt_page(struct bar_app *app, bool rescan_wifi) {
	if (app->detail_busy) return;
	const char *cmd = rescan_wifi
		? "dev=$(nmcli -t -f DEVICE,TYPE,STATE dev 2>/dev/null | awk -F: '$2==\"ethernet\"&&$3==\"connected\"{print $1; exit}'); "
		  "ip=$([ -n \"$dev\" ] && ip -4 -o addr show dev \"$dev\" 2>/dev/null | awk '{print $4; exit}' || true); "
		  "printf '%s|%s\\n' \"${dev:-" "}\" \"${ip:---}\"; "
		  "nmcli radio wifi 2>/dev/null || echo disabled; "
		  "echo '---SEC---'; "
		  "LC_ALL=C nmcli -t -f IN-USE,SSID,SIGNAL,SECURITY dev wifi list --rescan yes 2>/dev/null | head -n 30; "
		  "echo '---SEC---'; "
		  "LC_ALL=C bluetoothctl show 2>/dev/null | awk '/Powered:/{print $2; f=1; exit} END{if(!f) print \"no\"}'; "
		  "LC_ALL=C bluetoothctl devices 2>/dev/null | while read -r _ mac name; do "
		  "  [ -n \"$mac\" ] || continue; "
		  "  info=$(LC_ALL=C bluetoothctl info \"$mac\" 2>/dev/null); "
		  "  c=$(printf '%s\\n' \"$info\" | grep -q 'Connected: yes' && echo 1 || echo 0); "
		  "  p=$(printf '%s\\n' \"$info\" | grep -q 'Paired: yes' && echo 1 || echo 0); "
		  "  printf '%s|%s|%s|%s\\n' \"$mac\" \"${name:-$mac}\" \"$c\" \"$p\"; "
		  "done"
		: "dev=$(nmcli -t -f DEVICE,TYPE,STATE dev 2>/dev/null | awk -F: '$2==\"ethernet\"&&$3==\"connected\"{print $1; exit}'); "
		  "ip=$([ -n \"$dev\" ] && ip -4 -o addr show dev \"$dev\" 2>/dev/null | awk '{print $4; exit}' || true); "
		  "printf '%s|%s\\n' \"${dev:-" "}\" \"${ip:---}\"; "
		  "nmcli radio wifi 2>/dev/null || echo disabled; "
		  "echo '---SEC---'; "
		  "LC_ALL=C nmcli -t -f IN-USE,SSID,SIGNAL,SECURITY dev wifi list --rescan no 2>/dev/null | head -n 30; "
		  "echo '---SEC---'; "
		  "LC_ALL=C bluetoothctl show 2>/dev/null | awk '/Powered:/{print $2; f=1; exit} END{if(!f) print \"no\"}'; "
		  "LC_ALL=C bluetoothctl devices 2>/dev/null | while read -r _ mac name; do "
		  "  [ -n \"$mac\" ] || continue; "
		  "  info=$(LC_ALL=C bluetoothctl info \"$mac\" 2>/dev/null); "
		  "  c=$(printf '%s\\n' \"$info\" | grep -q 'Connected: yes' && echo 1 || echo 0); "
		  "  p=$(printf '%s\\n' \"$info\" | grep -q 'Paired: yes' && echo 1 || echo 0); "
		  "  printf '%s|%s|%s|%s\\n' \"$mac\" \"${name:-$mac}\" \"$c\" \"$p\"; "
		  "done";
	const char *const argv[] = {"/bin/sh", "-c", cmd, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) return;
	app->detail_busy = true;
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_net_bt_detail_done, app);
	g_object_unref(proc);
}

static void on_audio_sink_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *id = g_object_get_data(G_OBJECT(btn), "sink-id");
	if (!id || !id[0]) return;
	const char *const argv[] = {"wpctl", "set-default", id, NULL};
	run_fire_and_forget(argv);
	refresh_audio_page(app);
}

static const char *sink_svg_for_name(const char *name) {
	if (!name) return SVG_VOL;
	char *lo = g_ascii_strdown(name, -1);
	const char *svg = SVG_VOL;
	if (strstr(lo, "hdmi") || strstr(lo, "display") || strstr(lo, "dp") ||
			strstr(lo, "monitor") || strstr(lo, "aoc")) {
		svg = SVG_DISPLAY;
	} else if (strstr(lo, "blue") || strstr(lo, "head") || strstr(lo, "airpod") ||
			strstr(lo, "ear") || strstr(lo, "tws") || strstr(lo, "bud") ||
			strstr(lo, "sony") || strstr(lo, "bt")) {
		svg = SVG_HEADPHONES;
	}
	g_free(lo);
	return svg;
}

static void on_audio_detail_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	char *out = NULL;
	if (!g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &out, NULL, NULL) || !out) {
		g_free(out);
		return;
	}
	if (app->audio_sinks_box) {
		clear_box_children(app->audio_sinks_box);
		char **lines = g_strsplit(out, "\n", 16);
		int added = 0;
		for (int i = 0; lines[i] != NULL; i++) {
			if (!lines[i][0]) continue;
			char **cols = g_strsplit(lines[i], "|", 3);
			if (cols[0] && cols[1] && cols[2]) {
				bool active = (strcmp(cols[0], "1") == 0);
				GtkWidget *btn = gtk_button_new();
				gtk_widget_add_css_class(btn, "di-chip");
				gtk_widget_add_css_class(btn, "di-theme-btn");
				if (active) gtk_widget_add_css_class(btn, "di-chip-active");
				gtk_widget_set_hexpand(btn, TRUE);
				gtk_widget_set_focus_on_click(btn, FALSE);
				GtkWidget *ico = make_vector_icon_ex(app, NULL,
					sink_svg_for_name(cols[2]), 16,
					active ? ICON_ON_PRIMARY : ICON_ON_SURFACE, false);
				gtk_button_set_child(GTK_BUTTON(btn), ico);
				g_object_set_data_full(G_OBJECT(btn), "sink-id", g_strdup(cols[1]), g_free);
				g_signal_connect(btn, "clicked", G_CALLBACK(on_audio_sink_clicked), app);
				gtk_box_append(GTK_BOX(app->audio_sinks_box), btn);
				added++;
			}
			g_strfreev(cols);
		}
		if (added == 0) {
			GtkWidget *empty = gtk_label_new("—");
			gtk_widget_set_hexpand(empty, TRUE);
			gtk_widget_add_css_class(empty, "di-subtitle");
			gtk_box_append(GTK_BOX(app->audio_sinks_box), empty);
		}
		g_strfreev(lines);
	}
	g_free(out);
}

static void update_audio_mute_icon(struct bar_app *app) {
	if (app->audio_mute_img) gtk_widget_queue_draw(app->audio_mute_img);
}

static void refresh_audio_page(struct bar_app *app) {
	update_audio_mute_icon(app);
	if (app->audio_scale) {
		app->audio_scale_updating = true;
		gtk_range_set_value(GTK_RANGE(app->audio_scale), (double)app->cur_vol_pct);
		app->audio_scale_updating = false;
	}
	if (app->audio_pct_lbl) {
		char buf[24];
		snprintf(buf, sizeof(buf), "%d%%", app->cur_vol_pct);
		gtk_label_set_text(GTK_LABEL(app->audio_pct_lbl), buf);
	}
	const char *cmd =
		"wpctl status 2>/dev/null | awk '"
		"/├─ Sinks:/{in_s=1; next} "
		"/├─ /{if(in_s) exit} "
		"in_s && /[0-9]+\\./ {"
		"  act = (index($0, \"*\") > 0) ? 1 : 0;"
		"  line = $0; sub(/^[^0-9]*/, \"\", line);"
		"  split(line, a, \"\\\\.\"); id = a[1];"
		"  name = substr(line, length(id) + 2);"
		"  sub(/\\[vol:.*/, \"\", name); gsub(/^[ \\t]+|[ \\t]+$/, \"\", name);"
		"  if (id != \"\" && name != \"\") printf \"%d|%s|%s\\n\", act, id, name;"
		"}'";
	const char *const argv[] = {"/bin/sh", "-c", cmd, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) return;
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_audio_detail_done, app);
	g_object_unref(proc);
}

static void on_audio_scale_changed(GtkRange *range, gpointer user_data) {
	struct bar_app *app = user_data;
	if (app->audio_scale_updating) return;
	int val = (int)lround(gtk_range_get_value(range));
	app->cur_vol_pct = val;
	char pct_s[16];
	snprintf(pct_s, sizeof(pct_s), "%d%%", val);
	const char *const argv[] = {
		"wpctl", "set-volume", "-l", "1.5", "@DEFAULT_AUDIO_SINK@", pct_s, NULL};
	run_fire_and_forget(argv);
	if (app->audio_pct_lbl) gtk_label_set_text(GTK_LABEL(app->audio_pct_lbl), pct_s);
	if (app->vol_lbl) gtk_label_set_text(GTK_LABEL(app->vol_lbl), pct_s);
}

static void on_audio_mute_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	const char *const argv[] = {"wpctl", "set-mute", "@DEFAULT_AUDIO_SINK@", "toggle", NULL};
	run_fire_and_forget(argv);
	app->cur_vol_muted = !app->cur_vol_muted;
	update_audio_mute_icon(app);
}

static void on_audio_mic_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn; (void)user_data;
	const char *const argv[] = {"wpctl", "set-mute", "@DEFAULT_AUDIO_SOURCE@", "toggle", NULL};
	run_fire_and_forget(argv);
}

static void media_run_playerctl(struct bar_app *app, const char *action) {
	if (app && app->media_player_name[0]) {
		const char *const argv[] = {"playerctl", "-p", app->media_player_name, action, NULL};
		run_fire_and_forget(argv);
	} else {
		const char *const argv[] = {"playerctl", action, NULL};
		run_fire_and_forget(argv);
	}
}

static void on_media_prev_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (app) {
		app->media_pos_sec = 0.0;
		app->media_playing = true;
		app->media_act_grace_us = g_get_monotonic_time() + 1500000LL;
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
		if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
	}
	media_run_playerctl(app, "previous");
}

static void on_media_playpause_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (app) {
		app->media_playing = !app->media_playing;
		app->media_act_grace_us = g_get_monotonic_time() + 1500000LL;
		if (app->media_img) gtk_widget_queue_draw(app->media_img);
		if (app->media_play_img) gtk_widget_queue_draw(app->media_play_img);
		if (app->media_eq_bar) gtk_widget_queue_draw(app->media_eq_bar);
		if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
		if (app->media_playing) {
			start_media_eq_capture(app);
			if (app->island_page == ISLAND_SINGLE_HUB && app->hub_stack && app->hub_anim_tick == 0) {
				app->eq_last_us = 0;
				app->hub_anim_tick = gtk_widget_add_tick_callback(
					app->hub_stack, on_media_eq_tick, app, NULL);
			} else if (app->island_page == ISLAND_MEDIA && app->media_eq_area && app->eq_tick_id == 0) {
				app->eq_last_us = 0;
				app->eq_tick_id = gtk_widget_add_tick_callback(
					app->media_eq_area, on_media_eq_tick, app, NULL);
			}
		}
	}
	media_run_playerctl(app, "play-pause");
}

static void on_media_next_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (app) {
		app->media_pos_sec = 0.0;
		app->media_playing = true;
		app->media_act_grace_us = g_get_monotonic_time() + 1500000LL;
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
		if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
	}
	media_run_playerctl(app, "next");
}

static void parse_cava_eq_line(struct bar_app *app, const char *line) {
	double band_vals[EQ_BANDS];
	for (int b = 0; b < EQ_BANDS; b++) band_vals[b] = 0.14;

	const char *p = line;
	int idx = 0;
	while (*p && idx < EQ_BANDS) {
		char *end = NULL;
		long val = strtol(p, &end, 10);
		if (end == p) break;
		double norm = clamp_d((double)val / 1000.0, 0.0, 1.0);
		/* Slight treble lift so edge highs remain vivid next to center bass */
		double tilted = clamp_d(norm * (1.0 + 0.025 * (double)idx), 0.0, 1.0);
		band_vals[idx++] = clamp_d(0.14 + 0.84 * pow(tilted, 0.88), 0.14, 0.98);
		if (*end == ';') p = end + 1;
		else break;
	}
	if (idx == 0) return;

	for (int i = 0; i < EQ_BARS; i++) {
		int band = abs(i - (EQ_BANDS - 1));
		app->eq_target[i] = band_vals[band];
	}
	app->eq_has_audio = true;
}

static gboolean on_eq_cava_readable(gint fd, GIOCondition cond, gpointer user_data) {
	struct bar_app *app = user_data;
	if ((cond & (G_IO_ERR | G_IO_HUP | G_IO_NVAL)) && !(cond & G_IO_IN)) {
		stop_media_eq_capture(app);
		return G_SOURCE_REMOVE;
	}

	char buf[512];
	for (;;) {
		ssize_t nr = read(fd, buf, sizeof(buf));
		if (nr > 0) {
			for (ssize_t i = 0; i < nr; i++) {
				char ch = buf[i];
				if (ch == '\n') {
					app->eq_line_buf[app->eq_line_len] = '\0';
					if (app->eq_line_len > 0) {
						parse_cava_eq_line(app, app->eq_line_buf);
					}
					app->eq_line_len = 0;
				} else if (ch != '\r' && app->eq_line_len < (int)sizeof(app->eq_line_buf) - 1) {
					app->eq_line_buf[app->eq_line_len++] = ch;
				}
			}
		} else if (nr == 0) {
			stop_media_eq_capture(app);
			return G_SOURCE_REMOVE;
		} else {
			if (errno == EINTR) continue;
			if (errno == EAGAIN || errno == EWOULDBLOCK) break;
			stop_media_eq_capture(app);
			return G_SOURCE_REMOVE;
		}
	}
	return G_SOURCE_CONTINUE;
}

static void stop_media_eq_capture(struct bar_app *app) {
	if (app->eq_fd_src) {
		g_source_remove(app->eq_fd_src);
		app->eq_fd_src = 0;
	}
	app->eq_fd = -1;
	if (app->eq_proc) {
		g_subprocess_force_exit(app->eq_proc);
		g_clear_object(&app->eq_proc);
	}
	app->eq_line_len = 0;
	app->eq_has_audio = false;
	for (int i = 0; i < EQ_BARS; i++) app->eq_target[i] = 0.14;
}

static void start_media_eq_capture(struct bar_app *app) {
	if (app->eq_proc) return;
	const char *rt = g_get_user_runtime_dir();
	char cfg_path[256];
	snprintf(cfg_path, sizeof(cfg_path), "%s/tiny_bar_cava.conf",
		(rt && rt[0]) ? rt : "/tmp");
	static const char cfg_txt[] =
		"[general]\n"
		"framerate = 60\n"
		"bars = 15\n"
		"lower_cutoff_freq = 50\n"
		"higher_cutoff_freq = 10000\n"
		"sleep_timer = 0\n"
		"\n"
		"[input]\n"
		"method = pipewire\n"
		"source = auto\n"
		"\n"
		"[output]\n"
		"method = raw\n"
		"raw_target = /dev/stdout\n"
		"data_format = ascii\n"
		"ascii_max_range = 1000\n"
		"bar_delimiter = 59\n"
		"frame_delimiter = 10\n"
		"channels = mono\n"
		"\n"
		"[smoothing]\n"
		"monstercat = 1\n"
		"noise_reduction = 68\n";
	if (!g_file_set_contents(cfg_path, cfg_txt, -1, NULL)) return;

	GSubprocessLauncher *launcher = g_subprocess_launcher_new(
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE);
	const char *const argv[] = {"cava", "-p", cfg_path, NULL};
	GError *err = NULL;
	app->eq_proc = g_subprocess_launcher_spawnv(launcher, argv, &err);
	g_object_unref(launcher);
	if (!app->eq_proc) {
		if (err) g_error_free(err);
		return;
	}
	GInputStream *in = g_subprocess_get_stdout_pipe(app->eq_proc);
	if (!in || !G_IS_UNIX_INPUT_STREAM(in)) {
		stop_media_eq_capture(app);
		return;
	}
	int fd = g_unix_input_stream_get_fd(G_UNIX_INPUT_STREAM(in));
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
	app->eq_fd = fd;
	app->eq_line_len = 0;
	app->eq_fd_src = g_unix_fd_add(fd, G_IO_IN | G_IO_ERR | G_IO_HUP,
		on_eq_cava_readable, app);
}

static void __attribute__((unused)) on_media_eq_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	const struct m3_palette *m = &app->m3;
	int bars = EQ_BARS;
	double gap = 4.0;
	double bw = ((double)width - (double)(bars - 1) * gap) / (double)bars;
	if (bw < 2.5) bw = 2.5;
	double max_bar = 0.0;
	for (int i = 0; i < bars; i++) {
		if (app->eq_bars[i] > max_bar) max_bar = app->eq_bars[i];
	}
	bool active = app->media_playing || (app->eq_has_audio && max_bar > 0.18);
	for (int i = 0; i < bars; i++) {
		int sym = abs(i - (EQ_BANDS - 1));
		double v = (app->eq_has_audio || app->eq_proc != NULL) ? app->eq_bars[i] :
			(app->media_playing
				? (0.22 + 0.72 * fabs(sin(app->eq_phase * 2.4 + (double)sym * 0.55)))
				: 0.14);
		double bh = fmax(bw, v * (double)height);
		double bx = (double)i * (bw + gap);
		double by = ((double)height - bh) * 0.5;
		cairo_rounded_rect(cr, bx, by, bw, bh, bw * 0.5);
		if (active) {
			cairo_set_source_rgb(cr, m->primary[0], m->primary[1], m->primary[2]);
		} else {
			cairo_set_source_rgb(cr, m->surface_container_highest[0],
				m->surface_container_highest[1], m->surface_container_highest[2]);
		}
		cairo_fill(cr);
	}
}

static gboolean on_media_eq_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	bool is_hub_cb = (app && widget == app->hub_stack);
	if (!app || app->island_phase == ANIM_HIDDEN ||
			(is_hub_cb ? (app->island_page != ISLAND_SINGLE_HUB)
			           : (app->island_page != ISLAND_MEDIA))) {
		if (app) {
			if (!app->media_playing) stop_media_eq_capture(app);
			if (is_hub_cb) app->hub_anim_tick = 0;
			else app->eq_tick_id = 0;
			app->eq_last_us = 0;
		}
		return G_SOURCE_REMOVE;
	}
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	double dt = (app->eq_last_us > 0) ? ((double)(now_us - app->eq_last_us) / 1e6) : 0.016;
	if (dt < 0.0 || dt > 0.05) dt = 0.016;
	app->eq_last_us = now_us;
	app->eq_phase += dt * 2.7;
	if (app->media_playing) {
		app->vinyl_angle += dt * 0.65;
		if (app->vinyl_angle >= G_PI * 2.0) app->vinyl_angle -= G_PI * 2.0;
		app->hub_wave_phase += dt * 4.8;
		if (app->media_len_sec > 1.0) {
			app->media_pos_sec = fmin(app->media_len_sec, app->media_pos_sec + dt);
		} else {
			app->media_pos_sec = fmod(app->media_pos_sec + dt, 240.0);
		}
	}
	double arm_tgt = app->media_playing ? 1.0 : 0.0;
	app->tonearm_t = lerp_d(app->tonearm_t, arm_tgt, clamp_d(dt * 8.0, 0.0, 1.0));
	double max_tgt = 0.0;
	if (app->eq_has_audio && app->eq_proc != NULL) {
		for (int i = 0; i < EQ_BARS; i++) {
			if (app->eq_target[i] > max_tgt) max_tgt = app->eq_target[i];
		}
	}
	bool use_cava = app->eq_has_audio && (app->eq_proc != NULL) && (max_tgt > 0.16);
	for (int i = 0; i < EQ_BARS; i++) {
		double tgt = 0.14;
		if (use_cava) {
			tgt = app->eq_target[i];
		} else if (app->media_playing) {
			tgt = 0.22 + 0.58 * fabs(sin(app->eq_phase * (1.2 + (i % 5) * 0.25) + i * 0.55));
		}
		double speed = (tgt > app->eq_bars[i]) ? 28.0 : 12.0;
		double k = clamp_d(dt * speed, 0.0, 1.0);
		app->eq_bars[i] = lerp_d(app->eq_bars[i], tgt, k);
	}
	if (app->island_page == ISLAND_SINGLE_HUB) {
		if (app->hub_media_area && app->hub_active_tab == 1) gtk_widget_queue_draw(app->hub_media_area);
		if (app->hub_dash_area && app->hub_active_tab == 0) gtk_widget_queue_draw(app->hub_dash_area);
	} else {
		gtk_widget_queue_draw(widget);
		GtkWidget *par = gtk_widget_get_parent(widget);
		if (par) gtk_widget_queue_draw(par);
	}
	return G_SOURCE_CONTINUE;
}

static void on_media_bar_eq_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	const int bars = 8;
	const double gap = 2.2;
	double bw = ((double)width - (double)(bars - 1) * gap) / (double)bars;
	if (bw < 1.8) bw = 1.8;
	for (int i = 0; i < bars; i++) {
		double v = 0.16;
		if (app->media_playing) {
			if (app->eq_has_audio && app->eq_proc != NULL) {
				int idx = (i * (EQ_BARS - 1)) / (bars - 1);
				v = clamp_d(app->eq_bars[idx], 0.16, 1.0);
			} else {
				static const double freq[8] = {2.4, 3.1, 3.8, 3.3, 2.9, 3.6, 3.0, 2.3};
				static const double phase[8] = {0.0, 0.9, 1.7, 2.5, 3.4, 4.1, 4.9, 5.6};
				v = 0.22 + 0.72 * fabs(sin(app->eq_phase * freq[i] + phase[i]));
			}
		}
		double bh = fmax(bw, v * (double)height);
		double bx = (double)i * (bw + gap);
		double by = ((double)height - bh) * 0.5;
		cairo_rounded_rect(cr, bx, by, bw, bh, bw * 0.5);
		double c = app->bar_glass
			? (app->is_light_theme ? 0.08 : 0.96)
			: (app->is_light_theme ? 1.0 : 0.08);
		cairo_set_source_rgba(cr, c, c, c,
			app->media_playing ? 0.92 : 0.45);
		cairo_fill(cr);
	}
}

static gboolean on_media_bar_eq_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	double dt = (app->media_bar_last_us > 0)
		? ((double)(now_us - app->media_bar_last_us) / 1e6) : 0.016;
	if (dt < 0.0 || dt > 0.05) dt = 0.016;
	app->media_bar_last_us = now_us;

	if (app->media_playing) {
		if (!app->eq_proc) start_media_eq_capture(app);
		if (app->eq_tick_id == 0) {
			app->eq_phase += dt * 1.4;
			for (int i = 0; i < EQ_BARS; i++) {
				double tgt = app->eq_has_audio ? app->eq_target[i] : 0.16;
				double speed = (tgt > app->eq_bars[i]) ? 28.0 : 12.0;
				app->eq_bars[i] = lerp_d(app->eq_bars[i], tgt, clamp_d(dt * speed, 0.0, 1.0));
			}
		}
		gtk_widget_queue_draw(widget);
	} else {
		if (app->eq_proc && (app->island_phase == ANIM_HIDDEN || app->island_page != ISLAND_MEDIA)) {
			stop_media_eq_capture(app);
		}
	}
	return G_SOURCE_CONTINUE;
}

/* --- Material You Liquid Tank Telemetry (Screenshot 3 Inspiration) --- */

static void poll_sys_telemetry(struct bar_app *app) {
	FILE *fp = fopen("/proc/stat", "r");
	if (fp) {
		char tag[16] = {0};
		uint64_t u = 0, n = 0, s = 0, id = 0, io = 0, irq = 0, sirq = 0, st = 0;
		if (fscanf(fp, "%15s %lu %lu %lu %lu %lu %lu %lu %lu",
				tag, &u, &n, &s, &id, &io, &irq, &sirq, &st) >= 5) {
			uint64_t idle_all = id + io;
			uint64_t total = u + n + s + idle_all + irq + sirq + st;
			if (app->prev_cpu_total > 0 && total > app->prev_cpu_total) {
				double dt = (double)(total - app->prev_cpu_total);
				double di = (double)(idle_all - app->prev_cpu_idle);
				app->cpu_pct = clamp_d((1.0 - di / dt) * 100.0, 0.0, 100.0);
			}
			app->prev_cpu_total = total;
			app->prev_cpu_idle = idle_all;
		}
		fclose(fp);
	}

	fp = fopen("/proc/meminfo", "r");
	if (fp) {
		char k[64];
		uint64_t val = 0;
		uint64_t tot_kb = 0, avail_kb = 0;
		while (fscanf(fp, "%63s %lu %*s\n", k, &val) == 2) {
			if (strcmp(k, "MemTotal:") == 0) tot_kb = val;
			else if (strcmp(k, "MemAvailable:") == 0) avail_kb = val;
			if (tot_kb && avail_kb) break;
		}
		fclose(fp);
		if (tot_kb > 0) {
			uint64_t used_kb = (tot_kb > avail_kb) ? (tot_kb - avail_kb) : 0;
			app->ram_gb = (double)used_kb / (1024.0 * 1024.0);
			app->ram_pct = clamp_d((double)used_kb / (double)tot_kb * 100.0, 0.0, 100.0);
		}
	}

	app->has_temp = false;
	for (int z = 0; z < 8; z++) {
		char p[96];
		snprintf(p, sizeof(p), "/sys/class/thermal/thermal_zone%d/temp", z);
		fp = fopen(p, "r");
		if (fp) {
			long millic = 0;
			if (fscanf(fp, "%ld", &millic) == 1 && millic > 1000 && millic < 130000) {
				app->temp_c = (double)millic / 1000.0;
				app->has_temp = true;
				fclose(fp);
				break;
			}
			fclose(fp);
		}
	}
	if (app->hist_count < 36) {
		app->cpu_hist[app->hist_count] = app->cpu_pct;
		app->ram_hist[app->hist_count] = app->ram_pct;
		app->hist_count++;
	} else {
		memmove(&app->cpu_hist[0], &app->cpu_hist[1], 35 * sizeof(double));
		memmove(&app->ram_hist[0], &app->ram_hist[1], 35 * sizeof(double));
		app->cpu_hist[35] = app->cpu_pct;
		app->ram_hist[35] = app->ram_pct;
	}
	if (app->home_cpu_lbl) {
		char cb[64];
		snprintf(cb, sizeof(cb), "CPU %.0f%%  ·  %.0f°C", app->cpu_pct, app->temp_c);
		gtk_label_set_text(GTK_LABEL(app->home_cpu_lbl), cb);
	}
	if (app->home_ram_lbl) {
		char rb[64];
		snprintf(rb, sizeof(rb), "RAM %.1f G (%.0f%%)", app->ram_gb, app->ram_pct);
		gtk_label_set_text(GTK_LABEL(app->home_ram_lbl), rb);
	}
	if (app->home_uptime_lbl) {
		FILE *uf = fopen("/proc/uptime", "r");
		if (uf) {
			double up = 0;
			if (fscanf(uf, "%lf", &up) == 1) {
				int h = (int)(up / 3600.0);
				int m = ((int)up % 3600) / 60;
				char ub[64];
				snprintf(ub, sizeof(ub), "%s %dh %dm", TR("已运行", "Up"), h, m);
				gtk_label_set_text(GTK_LABEL(app->home_uptime_lbl), ub);
			}
			fclose(uf);
		}
	}
	if (app->home_chart_area) gtk_widget_queue_draw(app->home_chart_area);
	if (app->clock_tank_area) {
		gtk_widget_queue_draw(app->clock_tank_area);
	}
}

static void build_wave_path(cairo_t *cr, double x, double y, double w, double h,
		double base_y, double amp, double freq, double phase) {
	cairo_new_sub_path(cr);
	cairo_move_to(cr, x, y + h);
	int steps = (int)ceil(w / 3.0);
	if (steps < 8) steps = 8;
	for (int i = 0; i <= steps; i++) {
		double t = (double)i / (double)steps;
		double px = x + t * w;
		double py = base_y + amp * (0.72 * sin(t * 2.0 * G_PI * freq + phase)
			+ 0.28 * sin(t * 2.0 * G_PI * (freq * 1.8) - phase * 0.65));
		cairo_line_to(cr, px, py);
	}
	cairo_line_to(cr, x + w, y + h);
	cairo_close_path(cr);
}

static void draw_single_tank(cairo_t *cr, double x, double y, double w, double h,
		double frac, double phase, double seed, const double bg[3], const double fill[3],
		const double ink_dark[3], const double ink_light[3],
		const char *top_lbl, const char *val_lbl) {
	double r = 18.0;
	cairo_rounded_rect(cr, x, y, w, h, r);
	cairo_set_source_rgb(cr, bg[0], bg[1], bg[2]);
	cairo_fill(cr);

	cairo_save(cr);
	cairo_rounded_rect(cr, x, y, w, h, r);
	cairo_clip(cr);

	double clamped = clamp_d(frac, 0.14, 1.0);
	double fh = h * clamped;
	double fy = y + h - fh;
	double amp = (clamped > 0.94) ? 2.2 : 4.2;

	/* Back wave layer for liquid depth */
	build_wave_path(cr, x, y, w, h, fy - 1.5, amp * 0.9, 1.25, -phase * 0.85 + seed + 2.1);
	cairo_set_source_rgba(cr, fill[0], fill[1], fill[2], 0.36);
	cairo_fill(cr);

	/* Front primary wave */
	build_wave_path(cr, x, y, w, h, fy, amp, 1.05, phase + seed);
	cairo_set_source_rgb(cr, fill[0], fill[1], fill[2]);
	cairo_fill(cr);

	/* Subtle liquid crest highlight along the front wave */
	cairo_new_sub_path(cr);
	int steps = (int)ceil(w / 3.0);
	if (steps < 8) steps = 8;
	for (int i = 0; i <= steps; i++) {
		double t = (double)i / (double)steps;
		double px = x + t * w;
		double py = fy + amp * (0.72 * sin(t * 2.0 * G_PI * 1.05 + phase + seed)
			+ 0.28 * sin(t * 2.0 * G_PI * (1.05 * 1.8) - (phase + seed) * 0.65));
		if (i == 0) cairo_move_to(cr, px, py + 0.5);
		else cairo_line_to(cr, px, py + 0.5);
	}
	cairo_set_line_width(cr, 1.2);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.22);
	cairo_stroke(cr);

	cairo_restore(cr);

	/* Small label top-left */
	PangoLayout *l1 = pango_cairo_create_layout(cr);
	PangoFontDescription *d1 = pango_font_description_from_string("monospace Bold 8.5");
	pango_layout_set_font_description(l1, d1);
	pango_layout_set_text(l1, top_lbl, -1);
	const double *top_c = (frac > 0.85) ? ink_dark : ink_light;
	cairo_set_source_rgb(cr, top_c[0], top_c[1], top_c[2]);
	cairo_move_to(cr, x + 11.0, y + 10.0);
	pango_cairo_show_layout(cr, l1);
	pango_font_description_free(d1);
	g_object_unref(l1);

	/* Big value bottom-left */
	PangoLayout *l2 = pango_cairo_create_layout(cr);
	PangoFontDescription *d2 = pango_font_description_from_string("monospace Bold 13.5");
	pango_layout_set_font_description(l2, d2);
	pango_layout_set_text(l2, val_lbl, -1);
	int pw = 0, ph = 0;
	pango_layout_get_pixel_size(l2, &pw, &ph);
	const double *bot_c = ink_dark;
	cairo_set_source_rgb(cr, bot_c[0], bot_c[1], bot_c[2]);
	cairo_move_to(cr, x + 11.0, y + h - ph - 10.0);
	pango_cairo_show_layout(cr, l2);
	pango_font_description_free(d2);
	g_object_unref(l2);
}

static gboolean on_clock_tank_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	if (app->island_phase == ANIM_HIDDEN || app->island_page != ISLAND_CLOCK || app->clock_cal_view) {
		app->tank_tick_id = 0;
		app->tank_last_us = 0;
		return G_SOURCE_REMOVE;
	}
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	double dt = (app->tank_last_us > 0) ? ((double)(now_us - app->tank_last_us) / 1e6) : 0.016;
	if (dt < 0.0 || dt > 0.05) dt = 0.016;
	app->tank_last_us = now_us;
	app->tank_phase += dt * 2.6;
	gtk_widget_queue_draw(widget);
	GtkWidget *par = gtk_widget_get_parent(widget);
	if (par) gtk_widget_queue_draw(par);
	return G_SOURCE_CONTINUE;
}

static void __attribute__((unused)) on_clock_tank_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	const struct m3_palette *m = &app->m3;
	double gap = 8.0;
	double tw = ((double)width - gap * 2.0) / 3.0;
	double th = (double)height;

	char cpu_s[16], ram_s[16], tmp_s[16];
	snprintf(cpu_s, sizeof(cpu_s), "%.0f%%", app->cpu_pct);
	snprintf(ram_s, sizeof(ram_s), "%.1fG", app->ram_gb);
	if (app->has_temp) {
		snprintf(tmp_s, sizeof(tmp_s), "%.0f°", app->temp_c);
	} else {
		snprintf(tmp_s, sizeof(tmp_s), "%d%%", app->cur_vol_pct);
	}

	draw_single_tank(cr, 0.0, 0.0, tw, th, app->cpu_pct / 100.0, app->tank_phase, 0.0,
		m->surface_container, m->primary_container, m->on_primary_container,
		m->on_surface_variant, "CPU", cpu_s);
	draw_single_tank(cr, tw + gap, 0.0, tw, th, app->ram_pct / 100.0, app->tank_phase, 1.9,
		m->surface_container, m->primary, m->on_primary,
		m->on_surface_variant, "RAM", ram_s);
	draw_single_tank(cr, (tw + gap) * 2.0, 0.0, tw, th,
		app->has_temp ? (app->temp_c / 100.0) : ((double)app->cur_vol_pct / 100.0),
		app->tank_phase, 3.7,
		m->surface_container, m->tertiary, m->on_primary,
		m->on_surface_variant, app->has_temp ? "TEMP" : "VOL", tmp_s);
}

static void __attribute__((unused)) on_clock_flip_cal_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	app->clock_cal_view = !app->clock_cal_view;
	gtk_stack_set_visible_child_name(GTK_STACK(app->clock_sub_stack),
		app->clock_cal_view ? "cal" : "tanks");
	if (!app->clock_cal_view && app->clock_tank_area && app->tank_tick_id == 0) {
		app->tank_last_us = 0;
		app->tank_tick_id = gtk_widget_add_tick_callback(
			app->clock_tank_area, on_clock_tank_tick, app, NULL);
	}
}

static void __attribute__((unused)) on_clock_sec_toggle_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	app->clock_detailed = !app->clock_detailed;
	time_t now = time(NULL);
	struct tm tm_now;
	localtime_r(&now, &tm_now);
	char time_buf[64];
	if (app->clock_detailed) {
		strftime(time_buf, sizeof(time_buf), "%m-%d  %H : %M : %S", &tm_now);
	} else {
		strftime(time_buf, sizeof(time_buf), "%H : %M", &tm_now);
	}
	gtk_button_set_label(GTK_BUTTON(app->clock_btn), time_buf);
}

static void on_conn_seg_wifi_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	sync_conn_tab_ui(user_data, false);
}

static void on_conn_seg_bt_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	sync_conn_tab_ui(user_data, true);
}

/* --- Win11 Desktop Menu Handlers --- */

static void on_w11_display_sub_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	gtk_stack_set_visible_child_name(GTK_STACK(app->menu_stack), "display");
	sync_display_controls(app);
	int bw = gtk_widget_get_width(app->bar_win);
	int ow = (app->out_w > 0) ? app->out_w : (bw > 600 ? bw + 20 : 1280);
	int oh = (app->out_h > 0) ? (app->out_h - 50) : 670;
	app->menu_tw = 276.0;
	app->menu_th = 228.0;
	tiny_morph_bin_invalidate_cache(app->menu_card, false);
	app->menu_tx = clamp_d(app->menu_tx, 10.0, (double)ow - app->menu_tw - 12.0);
	app->menu_ty = clamp_d(app->menu_ty, 8.0, (double)oh - app->menu_th - 12.0);
	ensure_menu_tick(app);
}

static void on_w11_display_back_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	gtk_stack_set_visible_child_name(GTK_STACK(app->menu_stack), "main");
	app->menu_tw = 216.0;
	app->menu_th = 192.0;
	tiny_morph_bin_invalidate_cache(app->menu_card, false);
	ensure_menu_tick(app);
}

static void wp_save_dir(const char *dir) {
	if (!dir || !dir[0]) return;
	const char *cfg_home = getenv("XDG_CONFIG_HOME");
	char *cfg_dir = (cfg_home && cfg_home[0])
		? g_build_filename(cfg_home, "kasumi", NULL)
		: g_build_filename(g_get_home_dir(), ".config", "kasumi", NULL);
	g_mkdir_with_parents(cfg_dir, 0755);
	char *cfg = g_build_filename(cfg_dir, "wp_dir", NULL);
	g_free(cfg_dir);
	FILE *f = fopen(cfg, "w");
	if (f) {
		fprintf(f, "%s\n", dir);
		fclose(f);
	}
	g_free(cfg);
}



static void on_w11_wallpaper_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	hide_menu(app);
	show_island(app, ISLAND_WALLPAPER, NULL);
}

static void on_w11_terminal_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	ipc_send(app, "SPAWN_TERMINAL\n");
	hide_menu(app);
}

static void on_w11_files_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	spawn_tiny_files();
	hide_menu(app);
}

static void on_w11_apps_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	hide_menu(app);
	show_island(app, ISLAND_LAUNCHER, app->arch_btn);
}

/* --- Live System Polling --- */

static void update_network_fallback(struct bar_app *app) {
	DIR *dir = opendir("/sys/class/net");
	if (!dir) {
		gtk_label_set_text(GTK_LABEL(app->wifi_lbl), "离线");
		return;
	}
	char active_iface[256] = {0};
	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL) {
		if (ent->d_name[0] == '.' || strcmp(ent->d_name, "lo") == 0) continue;
		char path[320];
		snprintf(path, sizeof(path), "/sys/class/net/%s/operstate", ent->d_name);
		FILE *f = fopen(path, "r");
		if (!f) continue;
		char state[32] = {0};
		if (fgets(state, sizeof(state), f) && strncmp(state, "up", 2) == 0) {
			snprintf(active_iface, sizeof(active_iface), "%.63s", ent->d_name);
			fclose(f);
			break;
		}
		fclose(f);
	}
	closedir(dir);
	gtk_label_set_text(GTK_LABEL(app->wifi_lbl), active_iface[0] ? active_iface : "离线");
}

static void update_battery_label(struct bar_app *app) {
	DIR *dir = opendir("/sys/class/power_supply");
	if (!dir) {
		gtk_widget_set_visible(app->bat_btn, FALSE);
		return;
	}
	int cap = -1;
	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL) {
		if (strncmp(ent->d_name, "BAT", 3) != 0) continue;
		char path[320];
		snprintf(path, sizeof(path), "/sys/class/power_supply/%s/capacity", ent->d_name);
		FILE *f = fopen(path, "r");
		if (f) {
			if (fscanf(f, "%d", &cap) != 1) cap = -1;
			fclose(f);
			break;
		}
	}
	closedir(dir);
	if (cap >= 0) {
		char buf[32];
		snprintf(buf, sizeof(buf), "%d%%", cap);
		gtk_label_set_text(GTK_LABEL(app->bat_lbl), buf);
		gtk_widget_set_visible(app->bat_btn, TRUE);
	} else {
		gtk_widget_set_visible(app->bat_btn, FALSE);
	}
}

static void apply_media_art_tex(struct bar_app *app, GdkTexture *tex) {
	g_clear_object(&app->media_art_tex);
	app->media_art_tex = tex;
	bool has_tex = (tex != NULL);
	if (app->media_cover_bar) {
		gtk_image_set_from_paintable(GTK_IMAGE(app->media_cover_bar),
			has_tex ? GDK_PAINTABLE(tex) : NULL);
		gtk_widget_set_visible(app->media_cover_bar, has_tex);
	}
	if (app->s2_media_cover) {
		gtk_image_set_from_paintable(GTK_IMAGE(app->s2_media_cover),
			has_tex ? GDK_PAINTABLE(tex) : NULL);
		gtk_widget_set_visible(app->s2_media_cover, has_tex);
	}
	if (app->media_img) gtk_widget_set_visible(app->media_img, !has_tex);
	if (app->media_cover_isl) {
		gtk_image_set_from_paintable(GTK_IMAGE(app->media_cover_isl),
			has_tex ? GDK_PAINTABLE(tex) : NULL);
		gtk_widget_set_visible(app->media_cover_isl, has_tex);
	}
	if (app->media_disc_isl) gtk_widget_set_visible(app->media_disc_isl, !has_tex);
}

static void on_media_art_http_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	GBytes *bytes = NULL;
	if (g_subprocess_communicate_finish(G_SUBPROCESS(src), res, &bytes, NULL, NULL) && bytes) {
		if (g_bytes_get_size(bytes) > 0) {
			GdkTexture *tex = gdk_texture_new_from_bytes(bytes, NULL);
			if (tex) apply_media_art_tex(app, tex);
		}
		g_bytes_unref(bytes);
	}
}

static void update_media_art(struct bar_app *app, const char *art_url) {
	if (!art_url) art_url = "";
	if (strcmp(app->media_art_url, art_url) == 0) return;
	snprintf(app->media_art_url, sizeof(app->media_art_url), "%.*s",
		(int)(sizeof(app->media_art_url) - 1), art_url);
	if (!art_url[0]) {
		apply_media_art_tex(app, NULL);
		return;
	}
	if (g_str_has_prefix(art_url, "file://")) {
		GdkTexture *tex = NULL;
		char *path = g_filename_from_uri(art_url, NULL, NULL);
		if (path) {
			tex = gdk_texture_new_from_filename(path, NULL);
			g_free(path);
		}
		apply_media_art_tex(app, tex);
	} else if (g_str_has_prefix(art_url, "http://") || g_str_has_prefix(art_url, "https://")) {
		const char *const argv[] = {"curl", "-fsSL", "--max-time", "4", art_url, NULL};
		GSubprocess *proc = g_subprocess_newv(argv,
			G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
		if (proc) {
			g_subprocess_communicate_async(proc, NULL, NULL, on_media_art_http_done, app);
			g_object_unref(proc);
		}
	}
}

static void on_async_status_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	app->async_busy = false;
	char *stdout_buf = NULL;
	if (!g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &stdout_buf, NULL, NULL) ||
			!stdout_buf) {
		g_free(stdout_buf);
		return;
	}

	char **lines = g_strsplit(stdout_buf, "\n", 4);
	if (lines && lines[0] && strncmp(lines[0], "Volume:", 7) == 0) {
		double val = 0.0;
		if (sscanf(lines[0] + 7, "%lf", &val) == 1) {
			int pct = (int)lround(val * 100.0);
			bool muted = (strstr(lines[0], "MUTED") != NULL);
			app->cur_vol_pct = pct;
			app->cur_vol_muted = muted;
			char vbuf[24];
			snprintf(vbuf, sizeof(vbuf), "%d%%", pct);
			gtk_label_set_text(GTK_LABEL(app->vol_lbl), vbuf);
			if (app->vol_img) {
				gtk_widget_queue_draw(app->vol_img);
			}
			if (app->audio_mute_img) {
				gtk_widget_queue_draw(app->audio_mute_img);
			}
			if (app->island_page == ISLAND_AUDIO && app->audio_pct_lbl) {
				gtk_label_set_text(GTK_LABEL(app->audio_pct_lbl), vbuf);
			}
		}
	}

	if (lines && lines[0] && lines[1]) {
		char *sep = strchr(lines[1], '|');
		if (sep) {
			*sep = '\0';
			g_strstrip(lines[1]);
			const char *st = lines[1];
			char **meta = g_strsplit(sep + 1, "|||", 4);
			if (meta[0]) g_strstrip(meta[0]);
			if (meta[0] && meta[1]) g_strstrip(meta[1]);
			if (meta[0] && meta[1] && meta[2]) g_strstrip(meta[2]);
			if (meta[0] && meta[1] && meta[2] && meta[3]) g_strstrip(meta[3]);
			const char *title = (meta[0] && meta[0][0]) ? meta[0] : "";
			const char *artist = (meta[0] && meta[1] && meta[1][0]) ? meta[1] : "";
			const char *art_url = (meta[0] && meta[1] && meta[2] && meta[2][0]) ? meta[2] : "";
			const char *pname = (meta[0] && meta[1] && meta[2] && meta[3] && meta[3][0]) ? meta[3] : "";
			if (pname[0]) {
				g_strlcpy(app->media_player_name, pname, sizeof(app->media_player_name));
				g_strstrip(app->media_player_name);
			} else {
				app->media_player_name[0] = '\0';
			}
			bool in_grace = (g_get_monotonic_time() < app->media_act_grace_us);
			bool polled_playing = (strcmp(st, "Playing") == 0);
			if (title[0]) {
				if (!in_grace) app->media_playing = polled_playing;
				char bar_txt[256];
				if (artist[0]) {
					snprintf(bar_txt, sizeof(bar_txt), "%s - %s", title, artist);
				} else {
					snprintf(bar_txt, sizeof(bar_txt), "%s", title);
				}
				gtk_label_set_text(GTK_LABEL(app->media_lbl), bar_txt);
				snprintf(app->media_track_str, sizeof(app->media_track_str), "%.*s",
					(int)(sizeof(app->media_track_str) - 1), title);
				snprintf(app->media_artist_str, sizeof(app->media_artist_str), "%.*s",
					(int)(sizeof(app->media_artist_str) - 1), artist);
			} else if (polled_playing) {
				if (!in_grace) app->media_playing = true;
			} else {
				if (!in_grace) app->media_playing = false;
				gtk_label_set_text(GTK_LABEL(app->media_lbl), "--");
				snprintf(app->media_track_str, sizeof(app->media_track_str), "%s", TR("暂无播放", "Nothing playing"));
				app->media_artist_str[0] = '\0';
			}
			update_media_art(app, art_url);
			g_strfreev(meta);
			if (app->media_img) gtk_widget_queue_draw(app->media_img);
			if (app->media_title_lbl) {
				gtk_label_set_text(GTK_LABEL(app->media_title_lbl), app->media_track_str);
			}
			if (app->media_sub_lbl) {
				if (app->media_artist_str[0]) {
					gtk_label_set_text(GTK_LABEL(app->media_sub_lbl), app->media_artist_str);
				} else {
					gtk_label_set_text(GTK_LABEL(app->media_sub_lbl),
						app->media_playing ? TR("正在播放", "Playing") : TR("已暂停", "Paused"));
				}
			}
			if (app->media_play_img) {
				gtk_widget_queue_draw(app->media_play_img);
			}
			if (app->island_page == ISLAND_SINGLE_HUB) {
				start_media_eq_capture(app);
				if (app->hub_stack && app->hub_anim_tick == 0) {
					app->eq_last_us = 0;
					app->hub_anim_tick = gtk_widget_add_tick_callback(
						app->hub_stack, on_media_eq_tick, app, NULL);
				}
			} else if (app->island_page == ISLAND_MEDIA && app->media_eq_area && app->eq_tick_id == 0) {
				start_media_eq_capture(app);
				app->eq_last_us = 0;
				app->eq_tick_id = gtk_widget_add_tick_callback(
					app->media_eq_area, on_media_eq_tick, app, NULL);
			}
		}
	}

	if (lines && lines[0] && lines[1] && lines[2]) {
		g_strstrip(lines[2]);
		if (lines[2][0]) {
			gtk_label_set_text(GTK_LABEL(app->wifi_lbl), lines[2]);
			g_strlcpy(app->wifi_ssid_cur, lines[2], sizeof(app->wifi_ssid_cur));
			if (app->conn_wifi_hub_area) gtk_widget_queue_draw(app->conn_wifi_hub_area);
		} else {
			app->wifi_ssid_cur[0] = '\0';
			update_network_fallback(app);
		}
	}

	g_strfreev(lines);
	g_free(stdout_buf);
}

static void poll_async_status(struct bar_app *app) {
	if (app->async_busy) return;
	const char *cmd =
		"wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null || echo 'Volume: --'; "
		"p=\"\"; for x in $(playerctl -l 2>/dev/null); do "
		"  [ \"$(playerctl -p \"$x\" status 2>/dev/null)\" = \"Playing\" ] && p=\"$x\" && break; "
		"done; "
		"[ -z \"$p\" ] && p=$(playerctl -l 2>/dev/null | head -n1); "
		"if [ -n \"$p\" ]; then "
		"  st=$(playerctl -p \"$p\" status 2>/dev/null | tr -d '\\r\\n' || true); "
		"  tt=$(playerctl -p \"$p\" metadata --format '{{title}}|||{{artist}}|||{{mpris:artUrl}}' 2>/dev/null | tr -d '\\r\\n' || true); "
		"  printf '%s|%s|||%s\\n' \"$st\" \"$tt\" \"$p\"; "
		"else printf '|\\n'; fi; "
		"LC_ALL=C nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | sed -n 's/^yes://p' | head -n1";
	const char *const argv[] = {"/bin/sh", "-c", cmd, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) return;
	app->async_busy = true;
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_async_status_done, app);
	g_object_unref(proc);
}

static gboolean on_status_tick(gpointer user_data) {
	struct bar_app *app = user_data;
	time_t now = time(NULL);
	struct tm tm_now;
	localtime_r(&now, &tm_now);

	char time_buf[64];
	if (app->clock_detailed || app->bar_style == 2) {
		strftime(time_buf, sizeof(time_buf), "%m-%d  %H : %M : %S", &tm_now);
	} else {
		strftime(time_buf, sizeof(time_buf), "%H : %M", &tm_now);
	}
	gtk_button_set_label(GTK_BUTTON(app->clock_btn), time_buf);
	if (app->notch_lbl) {
		char nb[32];
		strftime(nb, sizeof(nb), "%H:%M", &tm_now);
		gtk_label_set_text(GTK_LABEL(app->notch_lbl), nb);
	}
	if (app->s2_time_lbl) {
		char t2[32];
		strftime(t2, sizeof(t2), "%H:%M:%S", &tm_now);
		gtk_label_set_text(GTK_LABEL(app->s2_time_lbl), t2);
	}
	if (app->s2_date_lbl) {
		static const char *const wd_zh[7] = {"周日","周一","周二","周三","周四","周五","周六"};
		char d2[48];
		if (!is_zh_locale()) {
			strftime(d2, sizeof(d2), "%a, %b %d", &tm_now);
		} else {
			int wdi = (tm_now.tm_wday >= 0 && tm_now.tm_wday < 7) ? tm_now.tm_wday : 0;
			snprintf(d2, sizeof(d2), "%02d月%02d日 %s",
				tm_now.tm_mon + 1, tm_now.tm_mday, wd_zh[wdi]);
		}
		gtk_label_set_text(GTK_LABEL(app->s2_date_lbl), d2);
	}
	if (app->s2_media_lbl) {
		gtk_label_set_text(GTK_LABEL(app->s2_media_lbl),
			app->media_track_str[0] ? app->media_track_str : TR("暂无播放", "Idle"));
	}
	if (app->s2_media_sub_lbl) {
		if (app->media_artist_str[0]) {
			gtk_label_set_text(GTK_LABEL(app->s2_media_sub_lbl), app->media_artist_str);
		} else {
			gtk_label_set_text(GTK_LABEL(app->s2_media_sub_lbl),
				app->media_playing ? TR("正在播放", "Playing") : TR("已暂停", "Paused"));
		}
	}
	if (app->s2_media_play_btn) {
		gtk_button_set_label(GTK_BUTTON(app->s2_media_play_btn),
			app->media_playing ? "⏸" : "▶");
	}
	usage_record_tick(app);
	app->hub_wave_phase += 0.35;

	if (app->island_page == ISLAND_SINGLE_HUB) {
		if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		if (app->hub_perf_area) gtk_widget_queue_draw(app->hub_perf_area);
		if (app->hub_weather_area) gtk_widget_queue_draw(app->hub_weather_area);
	}
	if (app->widgets && app->widgets->len > 0) {
		for (guint wi = 0; wi < app->widgets->len; wi++) {
			struct desk_widget *dw = g_ptr_array_index(app->widgets, wi);
			if (dw && dw->draw) gtk_widget_queue_draw(dw->draw);
		}
	}

	if (app->island_page == ISLAND_CLOCK) {
		if (app->clock_tank_area) {
			gtk_widget_queue_draw(app->clock_tank_area);
		}
		if (app->clock_hero_lbl) {
			char hbuf[32];
			strftime(hbuf, sizeof(hbuf), "%H:%M:%S", &tm_now);
			gtk_label_set_text(GTK_LABEL(app->clock_hero_lbl), hbuf);
		}
	}

	static int tick_count = 0;
	if (tick_count % 2 == 0) {
		update_battery_label(app);
		poll_async_status(app);
		if (app->island_page == ISLAND_CLOCK || app->island_page == ISLAND_SINGLE_HUB ||
				app->draw_open || (app->widgets && app->widgets->len > 0)) {
			poll_sys_telemetry(app);
			poll_ext_telemetry(app);
		}
	}
	if (tick_count % 60 == 0) {
		fetch_weather_async(app, false);
	}
	tick_count++;
	return G_SOURCE_CONTINUE;
}

/* --- IPC --- */

static void toggle_draw_pad(struct bar_app *app);

static void sync_bar_glass_blur(struct bar_app *app);
static void rebuild_dock_icons(struct bar_app *app);
static void update_dock_layout_and_input(struct bar_app *app);
static void set_dock_drawer_open(struct bar_app *app, bool open);

static void handle_ipc_line(struct bar_app *app, const char *line) {
	if (strncmp(line, "SHOT_CLIPBOARD ", 15) == 0) {
		const char *spath = line + 15;
		if (spath[0]) {
			GdkTexture *tex = gdk_texture_new_from_filename(spath, NULL);
			if (tex) {
				GdkClipboard *cb = gdk_display_get_clipboard(gdk_display_get_default());
				if (cb) gdk_clipboard_set_texture(cb, tex);
				g_object_unref(tex);
			}
		}
		return;
	}
	if (strcmp(line, "TOGGLE_LAUNCHER") == 0) {
		toggle_island(app, ISLAND_LAUNCHER, app->arch_btn);
	} else if (strcmp(line, "HIDE_LAUNCHER") == 0) {
		hide_island(app);
	} else if (strcmp(line, "HIDE_MENU") == 0) {
		hide_menu(app);
	} else if (strcmp(line, "HIDE_DRAW") == 0) {
		if (app->draw_open) toggle_draw_pad(app);
	} else if (strcmp(line, "HIDE_DOCK_DRAWER") == 0) {
		if (app->dock_drawer_open) set_dock_drawer_open(app, false);
	} else if (strcmp(line, "CANCEL_DOCK_DRAG") == 0) {
		if (app->active_dock_drag_src) {
			GtkDragSource *src = app->active_dock_drag_src;
			app->active_dock_drag_src = NULL;
			gtk_drag_source_drag_cancel(src);
			g_object_unref(src);
		}
		if (app->dock_shell) gtk_widget_remove_css_class(app->dock_shell, "dock-shell-drop");
		if (app->dock_drop_bar) gtk_widget_set_visible(app->dock_drop_bar, FALSE);
	} else if (strcmp(line, "TOGGLE_HOTKEYS") == 0) {
		extern void toggle_hotkeys_modal(struct bar_app *app);
		toggle_hotkeys_modal(app);
	} else if (strncmp(line, "DESKTOP_MENU ", 13) == 0) {
		/* Right-click desktop menu disabled; display settings moved into Settings panel */
		(void)0;
	} else if (strncmp(line, "THEME_SEED ", 11) == 0) {
		double sr = 0.816, sg = 0.737, sb = 1.000;
		if (sscanf(line + 11, "%lf %lf %lf", &sr, &sg, &sb) == 3) {
			if (fabs(sr - app->seed_r) > 0.004 ||
					fabs(sg - app->seed_g) > 0.004 ||
					fabs(sb - app->seed_b) > 0.004) {
				app->seed_r = sr;
				app->seed_g = sg;
				app->seed_b = sb;
				start_theme_transition(app, false);
			}
		}
	} else if (strncmp(line, "OUT_INFO ", 9) == 0) {
		char oname[64] = {0};
		int w = 0, h = 0, mhz = 0;
		if (sscanf(line + 9, "%63s %d %d %d", oname, &w, &h, &mhz) >= 4) {
			snprintf(app->out_name, sizeof(app->out_name), "%s", oname);
			app->out_w = w;
			if (app->bar_glass) sync_bar_glass_blur(app);
			app->out_h = h;
			if (app->dock_win && app->dock_enabled) update_dock_layout_and_input(app);
			app->out_mhz = mhz;
			app->num_pending_modes = 0;
		}
	} else if (strncmp(line, "OUT_MODE ", 9) == 0) {
		int mw = 0, mh = 0, mmhz = 0;
		if (sscanf(line + 9, "%d %d %d", &mw, &mh, &mmhz) == 3 &&
				app->num_pending_modes < MAX_OUT_MODES) {
			app->pending_modes[app->num_pending_modes++] =
				(struct out_mode_entry){mw, mh, mmhz};
		}
	} else if (strcmp(line, "OUT_MODES_END") == 0) {
		app->num_out_modes = app->num_pending_modes;
		if (app->num_out_modes > 0) {
			memcpy(app->out_modes, app->pending_modes,
				(size_t)app->num_out_modes * sizeof(app->out_modes[0]));
		}
		if (app->menu_phase == ANIM_OPEN || app->menu_phase == ANIM_OPENING ||
				(app->island_phase != ANIM_HIDDEN && app->island_page == ISLAND_HOME)) {
			sync_display_controls(app);
		}
		if (app->disp_cur_lbl && app->out_w > 0 && app->out_h > 0) {
			char cur_buf[128];
			snprintf(cur_buf, sizeof(cur_buf), "%s %d × %d @ %dHz",
				TR("当前：", "Current:"), app->out_w, app->out_h,
				(app->out_mhz > 0) ? (int)lround((double)app->out_mhz / 1000.0) : 60);
			gtk_label_set_text(GTK_LABEL(app->disp_cur_lbl), cur_buf);
		}
		if (app->bar_win) gtk_widget_queue_draw(app->bar_win);
		if (app->ws_area) gtk_widget_queue_draw(app->ws_area);
		if (app->draw_card) gtk_widget_queue_draw(app->draw_card);
		if (app->draw_win) gtk_widget_queue_draw(app->draw_win);
	if (app->dock_drw_fade) gtk_widget_queue_draw(app->dock_drw_fade);
	if (app->dock_drawer_card) {
		if (app->dock_style == 1) {
			static const double glass_rgb[3] = {0.075, 0.105, 0.148};
			double bg_a = app->bar_glass ? 0.80 : 0.64;
			tiny_morph_bin_set_bg(app->dock_drawer_card, glass_rgb,
				(app->dock_drawer_open ? bg_a : bg_a * app->dd_alpha));
		} else {
			tiny_morph_bin_set_bg(app->dock_drawer_card, app->m3.surface,
				app->dock_drawer_open ? 1.0 : app->dd_alpha);
		}
		tiny_morph_bin_invalidate_cache(app->dock_drawer_card, false);
		gtk_widget_queue_draw(app->dock_drawer_card);
	}
	} else if (strncmp(line, "WS ", 3) == 0) {
		int ws = 1, mask = 0, count = app->num_workspaces;
		int parsed = sscanf(line + 3, "%d %d %d", &ws, &mask, &count);
		if (parsed >= 1) {
			if (parsed >= 3) {
				count = clamp_int(count, 1, MAX_WORKSPACES);
				if (count != app->num_workspaces) {
					app->num_workspaces = count;
					if (app->ws_area) {
						gtk_drawing_area_set_content_width(
							GTK_DRAWING_AREA(app->ws_area), ws_area_w(count));
					}
					if (app->active_ws >= count) app->active_ws = count - 1;
					double max_gx = ws_slot_x(count - 1);
					if (app->glider_x > max_gx) app->glider_x = max_gx;
				}
			}
			app->occupied_mask = mask;
			if (ws >= 1 && ws <= app->num_workspaces && (ws - 1) != app->active_ws) {
				start_ws_glide_to(app, ws - 1);
			}
			if (app->ws_area) gtk_widget_queue_draw(app->ws_area);
		}
	} else if (strcmp(line, "WIN_BEGIN") == 0) {
		app->collecting_wins = true;
		if (!app->pending_wins) {
			app->pending_wins = g_ptr_array_new_with_free_func(free_win_entry);
		} else {
			g_ptr_array_set_size(app->pending_wins, 0);
		}
	} else if (strncmp(line, "WIN ", 4) == 0 && app->collecting_wins) {
		const char *p = line + 4;
		const char *sp1 = strchr(p, ' ');
		if (!sp1) return;
		const char *sp2 = strchr(sp1 + 1, ' ');
		if (!sp2) return;
		const char *sp3 = strchr(sp2 + 1, ' ');
		if (!sp3) return;
		struct win_entry *w = g_new0(struct win_entry, 1);
		w->id = g_strndup(p, (gsize)(sp1 - p));
		w->focused = (sp1[1] == '1');
		w->ws = atoi(sp2 + 1);
		const char *rest = sp3 + 1;
		const char *tab = strchr(rest, '\t');
		if (tab) {
			w->app_id = g_strndup(rest, (gsize)(tab - rest));
			w->title = g_strdup(tab + 1);
		} else {
			w->app_id = g_strdup("");
			w->title = g_strdup(rest);
		}
		g_ptr_array_add(app->pending_wins, w);
	} else if (strcmp(line, "WIN_END") == 0) {
		app->collecting_wins = false;
		rebuild_running_pills(app);
	}
}

static gboolean on_ipc_readable(GIOChannel *src, GIOCondition cond, gpointer user_data) {
	(void)src;
	struct bar_app *app = user_data;
	if (cond & (G_IO_HUP | G_IO_ERR)) {
		g_application_quit(G_APPLICATION(app->gtk_app));
		return G_SOURCE_REMOVE;
	}
	char buf[2048];
	ssize_t n = read(app->ipc_fd, buf, sizeof(buf));
	if (n <= 0) {
		if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
			g_application_quit(G_APPLICATION(app->gtk_app));
			return G_SOURCE_REMOVE;
		}
		return G_SOURCE_CONTINUE;
	}
	g_string_append_len(app->ipc_buf, buf, n);
	char *nl;
	while ((nl = strchr(app->ipc_buf->str, '\n')) != NULL) {
		gsize line_len = (gsize)(nl - app->ipc_buf->str);
		char *line = g_strndup(app->ipc_buf->str, line_len);
		handle_ipc_line(app, line);
		g_free(line);
		g_string_erase(app->ipc_buf, 0, (gssize)(line_len + 1));
	}
	return G_SOURCE_CONTINUE;
}

static void connect_ipc(struct bar_app *app) {
	app->ipc_fd = -1;
	app->ipc_buf = g_string_new(NULL);
	const char *sock_path = getenv("TINY_NIRI_SOCK");
	if (!sock_path || !sock_path[0]) return;

	int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (fd < 0) return;
	struct sockaddr_un addr = {0};
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", sock_path);
	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		close(fd);
		return;
	}
	app->ipc_fd = fd;
	app->ipc_chan = g_io_channel_unix_new(fd);
	g_io_add_watch(app->ipc_chan, G_IO_IN | G_IO_HUP | G_IO_ERR, on_ipc_readable, app);
}

/* --- Dynamic Island & Win11 Menu Builders --- */

static bool wp_is_video_ext(const char *name) {
	if (!name) return false;
	const char *dot = strrchr(name, '.');
	if (!dot) return false;
	return g_ascii_strcasecmp(dot, ".mp4") == 0 ||
		g_ascii_strcasecmp(dot, ".webm") == 0 ||
		g_ascii_strcasecmp(dot, ".mkv") == 0 ||
		g_ascii_strcasecmp(dot, ".mov") == 0;
}

static bool wp_is_supported_file(const char *name) {
	if (!name || name[0] == '.') return false;
	const char *dot = strrchr(name, '.');
	if (!dot) return false;
	return g_ascii_strcasecmp(dot, ".png") == 0 ||
		g_ascii_strcasecmp(dot, ".jpg") == 0 ||
		g_ascii_strcasecmp(dot, ".jpeg") == 0 ||
		g_ascii_strcasecmp(dot, ".webp") == 0 ||
		g_ascii_strcasecmp(dot, ".bmp") == 0 ||
		wp_is_video_ext(name);
}

static void wp_read_saved_active_path(struct bar_app *app) {
	if (app->wp_active_path && app->wp_active_path[0]) return;
	const char *cfg_home = getenv("XDG_CONFIG_HOME");
	char *cfg = (cfg_home && cfg_home[0])
		? g_build_filename(cfg_home, "kasumi", "config", NULL)
		: g_build_filename(g_get_home_dir(), ".config", "kasumi", "config", NULL);
	FILE *f = fopen(cfg, "r");
	g_free(cfg);
	if (!f) return;
	char line[640];
	while (fgets(line, sizeof(line), f)) {
		size_t len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
		if (strncmp(line, "wallpaper=", 10) == 0 && line[10]) {
			g_free(app->wp_active_path);
			app->wp_active_path = g_strdup(line + 10);
			break;
		}
	}
	fclose(f);
}

static GdkTexture *wp_load_square_thumb(const char *path, bool is_video) {
	char *load_path = NULL;
	if (is_video) {
		g_mkdir_with_parents("/tmp/tiny_niri_wp_thumbs", 0755);
		guint h = g_str_hash(path);
		load_path = g_strdup_printf("/tmp/tiny_niri_wp_thumbs/v_%08x.jpg", h);
		if (!g_file_test(load_path, G_FILE_TEST_EXISTS)) {
			char *argv1[] = {
				"ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
				"-ss", "00:00:00.5", "-i", (char *)path,
				"-frames:v", "1",
				"-vf", "scale=272:272:force_original_aspect_ratio=increase,crop=272:272",
				load_path, NULL
			};
			g_spawn_sync(NULL, argv1, NULL,
				G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
				NULL, NULL, NULL, NULL, NULL, NULL);
			if (!g_file_test(load_path, G_FILE_TEST_EXISTS)) {
				char *argv2[] = {
					"ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
					"-i", (char *)path,
					"-frames:v", "1",
					"-vf", "scale=272:272:force_original_aspect_ratio=increase,crop=272:272",
					load_path, NULL
				};
				g_spawn_sync(NULL, argv2, NULL,
					G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
					NULL, NULL, NULL, NULL, NULL, NULL);
			}
		}
	}
	const char *img_path = load_path ? load_path : path;
	GdkPixbuf *raw = gdk_pixbuf_new_from_file_at_scale(img_path, 272, 272, TRUE, NULL);
	g_free(load_path);
	if (!raw) return NULL;

	int pw = gdk_pixbuf_get_width(raw);
	int ph = gdk_pixbuf_get_height(raw);
	int side = (pw < ph) ? pw : ph;
	int ox = (pw - side) / 2;
	int oy = (ph - side) / 2;
	GdkPixbuf *sub = gdk_pixbuf_new_subpixbuf(raw, ox, oy, side, side);
	GdkPixbuf *sq = gdk_pixbuf_scale_simple(sub, 136, 136, GDK_INTERP_BILINEAR);
	g_object_unref(sub);
	g_object_unref(raw);
	if (!sq) return NULL;

	int nch = gdk_pixbuf_get_n_channels(sq);
	int rs = gdk_pixbuf_get_rowstride(sq);
	gsize sz = (gsize)rs * (gsize)gdk_pixbuf_get_height(sq);
	GBytes *bytes = g_bytes_new(gdk_pixbuf_read_pixels(sq), sz);
	GdkTexture *tex = gdk_memory_texture_new(
		gdk_pixbuf_get_width(sq), gdk_pixbuf_get_height(sq),
		(nch == 4) ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8,
		bytes, (gsize)rs);
	g_bytes_unref(bytes);
	g_object_unref(sq);
	return tex;
}

static void wp_sync_active_cards(struct bar_app *app) {
	if (!app->wp_flow_box) return;
	for (GtkWidget *c = gtk_widget_get_first_child(app->wp_flow_box);
			c != NULL; c = gtk_widget_get_next_sibling(c)) {
		const char *p = g_object_get_data(G_OBJECT(c), "wp-path");
		GtkWidget *card = gtk_flow_box_child_get_child(GTK_FLOW_BOX_CHILD(c));
		if (!card) continue;
		if (p && app->wp_active_path && strcmp(p, app->wp_active_path) == 0) {
			gtk_widget_add_css_class(card, "wp-card-active");
		} else {
			gtk_widget_remove_css_class(card, "wp-card-active");
		}
	}
}

static void wp_apply_path(struct bar_app *app, const char *path) {
	if (!path || !path[0]) return;
	g_free(app->wp_active_path);
	app->wp_active_path = g_strdup(path);
	wp_sync_active_cards(app);
	char *msg = g_strdup_printf("SET_WALLPAPER %s\n", path);
	ipc_send(app, msg);
	g_free(msg);
}

static void wp_navigate_to(struct bar_app *app, const char *dir) {
	if (!dir || !dir[0] || !g_file_test(dir, G_FILE_TEST_IS_DIR)) return;
	char *copy = g_strdup(dir);
	g_free(app->wp_dir);
	app->wp_dir = copy;
	wp_save_dir(app->wp_dir);
	if (app->wp_search_entry &&
			gtk_editable_get_text(GTK_EDITABLE(app->wp_search_entry))[0] != '\0') {
		gtk_editable_set_text(GTK_EDITABLE(app->wp_search_entry), "");
	}
	app->wp_loaded = false;
	populate_wallpaper_grid(app);
}

static void on_wp_child_activated(GtkFlowBox *box, GtkFlowBoxChild *child, gpointer user_data) {
	(void)box;
	struct bar_app *app = user_data;
	const char *path = g_object_get_data(G_OBJECT(child), "wp-path");
	gboolean is_dir = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(child), "wp-is-dir"));
	if (is_dir) {
		wp_navigate_to(app, path);
	} else {
		wp_apply_path(app, path);
	}
}

static gboolean wp_filter_func(GtkFlowBoxChild *child, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *q = app->wp_search_entry
		? gtk_editable_get_text(GTK_EDITABLE(app->wp_search_entry)) : "";
	if (!q || !q[0]) return TRUE;
	const char *hay = g_object_get_data(G_OBJECT(child), "wp-name-lower");
	if (!hay) return FALSE;
	char *ql = g_utf8_strdown(q, -1);
	gboolean ok = (strstr(hay, ql) != NULL);
	g_free(ql);
	return ok;
}

static void on_wp_search_changed(GtkEditable *entry, gpointer user_data) {
	(void)entry;
	struct bar_app *app = user_data;
	if (app->wp_flow_box) {
		gtk_flow_box_invalidate_filter(GTK_FLOW_BOX(app->wp_flow_box));
	}
}

static void on_wp_search_activate(GtkEntry *entry, gpointer user_data) {
	(void)entry;
	struct bar_app *app = user_data;
	if (!app->wp_flow_box) return;
	for (GtkWidget *c = gtk_widget_get_first_child(app->wp_flow_box);
			c != NULL; c = gtk_widget_get_next_sibling(c)) {
		GtkFlowBoxChild *fc = GTK_FLOW_BOX_CHILD(c);
		if (wp_filter_func(fc, app)) {
			const char *path = g_object_get_data(G_OBJECT(fc), "wp-path");
			gboolean is_dir = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(fc), "wp-is-dir"));
			if (is_dir) wp_navigate_to(app, path);
			else wp_apply_path(app, path);
			break;
		}
	}
}

static const char *SVG_WP_FOLDER_OUTLINE =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='#000' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M3 7a2 2 0 0 1 2-2h4.2l2 2.2H19a2 2 0 0 1 2 2v8.8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V7z'/></svg>";

static void wp_load_saved_dir(struct bar_app *app) {
	if (app->wp_dir && app->wp_dir[0] && g_file_test(app->wp_dir, G_FILE_TEST_IS_DIR)) return;
	g_free(app->wp_dir);
	app->wp_dir = NULL;
	const char *cfg_home = getenv("XDG_CONFIG_HOME");
	char *cfg = (cfg_home && cfg_home[0])
		? g_build_filename(cfg_home, "kasumi", "wp_dir", NULL)
		: g_build_filename(g_get_home_dir(), ".config", "kasumi", "wp_dir", NULL);
	FILE *f = fopen(cfg, "r");
	g_free(cfg);
	if (f) {
		char line[640];
		if (fgets(line, sizeof(line), f)) {
			size_t len = strlen(line);
			while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
			if (line[0] && g_file_test(line, G_FILE_TEST_IS_DIR)) {
				app->wp_dir = g_strdup(line);
			}
		}
		fclose(f);
	}
	if (!app->wp_dir) {
		char *pic = g_build_filename(g_get_home_dir(), "Pictures", NULL);
		if (g_file_test(pic, G_FILE_TEST_IS_DIR)) {
			app->wp_dir = pic;
		} else {
			g_free(pic);
			app->wp_dir = g_strdup(g_get_home_dir());
		}
	}
}

static void on_wp_up_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (!app->wp_dir || strcmp(app->wp_dir, "/") == 0) return;
	char *parent = g_path_get_dirname(app->wp_dir);
	if (parent && strcmp(parent, app->wp_dir) != 0) {
		wp_navigate_to(app, parent);
	}
	g_free(parent);
}

static void on_wp_home_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	wp_navigate_to(user_data, g_get_home_dir());
}

static void on_wp_refresh_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	app->wp_loaded = false;
	populate_wallpaper_grid(app);
}

static gint wp_cmp_paths(gconstpointer a, gconstpointer b) {
	const char *pa = *(const char *const *)a;
	const char *pb = *(const char *const *)b;
	const char *ba = strrchr(pa, '/');
	const char *bb = strrchr(pb, '/');
	return g_ascii_strcasecmp(ba ? ba + 1 : pa, bb ? bb + 1 : pb);
}

struct wp_thumb_job {
	struct bar_app *app;
	guint gen;
	guint idx_offset;
	GPtrArray *paths;
};

struct wp_thumb_done {
	struct bar_app *app;
	guint gen;
	guint idx;
	GdkTexture *tex;
};

static gboolean wp_apply_thumb_idle(gpointer data) {
	struct wp_thumb_done *d = data;
	if (d->app && d->app->wp_flow_box && d->gen == d->app->wp_load_gen && d->tex) {
		GtkFlowBoxChild *fc = gtk_flow_box_get_child_at_index(
			GTK_FLOW_BOX(d->app->wp_flow_box), (gint)d->idx);
		if (fc) {
			GtkWidget *pic = g_object_get_data(G_OBJECT(fc), "wp-pic");
			if (pic && GTK_IS_PICTURE(pic)) {
				gtk_picture_set_paintable(GTK_PICTURE(pic), GDK_PAINTABLE(d->tex));
			}
		}
	}
	if (d->tex) g_object_unref(d->tex);
	g_free(d);
	return G_SOURCE_REMOVE;
}

static gpointer wp_thumb_worker(gpointer data) {
	struct wp_thumb_job *job = data;
	for (guint i = 0; i < job->paths->len; i++) {
		if (g_atomic_int_get((gint *)&job->app->wp_load_gen) != (gint)job->gen) {
			break;
		}
		const char *p = g_ptr_array_index(job->paths, i);
		const char *base = strrchr(p, '/');
		const char *fname = base ? base + 1 : p;
		GdkTexture *tex = wp_load_square_thumb(p, wp_is_video_ext(fname));
		if (tex) {
			struct wp_thumb_done *done = g_new0(struct wp_thumb_done, 1);
			done->app = job->app;
			done->gen = job->gen;
			done->idx = job->idx_offset + i;
			done->tex = tex;
			g_idle_add(wp_apply_thumb_idle, done);
		}
	}
	g_ptr_array_free(job->paths, TRUE);
	g_free(job);
	return NULL;
}

static void populate_wallpaper_grid(struct bar_app *app) {
	if (!app->wp_flow_box) return;
	wp_read_saved_active_path(app);
	wp_load_saved_dir(app);

	guint gen = (guint)g_atomic_int_add((gint *)&app->wp_load_gen, 1) + 1;

	GtkWidget *child;
	while ((child = gtk_widget_get_first_child(app->wp_flow_box)) != NULL) {
		gtk_flow_box_remove(GTK_FLOW_BOX(app->wp_flow_box), child);
	}

	if (app->wp_up_btn) {
		gtk_widget_set_sensitive(app->wp_up_btn,
			app->wp_dir && strcmp(app->wp_dir, "/") != 0);
	}

	GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
	GPtrArray *files = g_ptr_array_new_with_free_func(g_free);
	GDir *d = g_dir_open(app->wp_dir, 0, NULL);
	if (d) {
		const char *name;
		while ((name = g_dir_read_name(d)) != NULL) {
			if (name[0] == '.') continue;
			char *full = g_build_filename(app->wp_dir, name, NULL);
			if (g_file_test(full, G_FILE_TEST_IS_DIR)) {
				g_ptr_array_add(dirs, full);
			} else if (wp_is_supported_file(name) && g_file_test(full, G_FILE_TEST_IS_REGULAR)) {
				g_ptr_array_add(files, full);
			} else {
				g_free(full);
			}
		}
		g_dir_close(d);
	}
	g_ptr_array_sort(dirs, wp_cmp_paths);
	g_ptr_array_sort(files, wp_cmp_paths);

	/* 1. Folder cards first (just like the reference design) */
	for (guint i = 0; i < dirs->len; i++) {
		const char *p = g_ptr_array_index(dirs, i);
		const char *base = strrchr(p, '/');
		const char *fname = base ? base + 1 : p;

		GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
		gtk_widget_add_css_class(card, "wp-card");
		gtk_widget_set_halign(card, GTK_ALIGN_CENTER);

		GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
		gtk_widget_set_size_request(box, 136, 136);
		gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
		gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
		gtk_widget_add_css_class(box, "wp-folder-frame");

		GtkWidget *ico = make_vector_icon_ex(app, NULL, SVG_WP_FOLDER_OUTLINE, 44, ICON_ON_SURFACE, false);
		gtk_widget_set_halign(ico, GTK_ALIGN_CENTER);
		gtk_widget_set_valign(ico, GTK_ALIGN_CENTER);
		gtk_widget_set_hexpand(ico, TRUE);
		gtk_widget_set_vexpand(ico, TRUE);
		gtk_box_append(GTK_BOX(box), ico);

		GtkWidget *lbl = gtk_label_new(fname);
		gtk_widget_add_css_class(lbl, "wp-name");
		gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
		gtk_label_set_max_width_chars(GTK_LABEL(lbl), 16);
		gtk_widget_set_halign(lbl, GTK_ALIGN_CENTER);

		gtk_box_append(GTK_BOX(card), box);
		gtk_box_append(GTK_BOX(card), lbl);

		GtkWidget *fc = gtk_flow_box_child_new();
		gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(fc), card);
		g_object_set_data(G_OBJECT(fc), "wp-is-dir", GINT_TO_POINTER(1));
		g_object_set_data_full(G_OBJECT(fc), "wp-path", g_strdup(p), g_free);
		g_object_set_data_full(G_OBJECT(fc), "wp-name-lower", g_utf8_strdown(fname, -1), g_free);
		gtk_flow_box_insert(GTK_FLOW_BOX(app->wp_flow_box), fc, -1);
	}
	guint dir_count = dirs->len;
	g_ptr_array_free(dirs, TRUE);

	/* 2. Image & MP4 wallpaper cards */
	for (guint i = 0; i < files->len; i++) {
		const char *p = g_ptr_array_index(files, i);
		const char *base = strrchr(p, '/');
		const char *fname = base ? base + 1 : p;
		bool is_vid = wp_is_video_ext(fname);

		GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
		gtk_widget_add_css_class(card, "wp-card");
		gtk_widget_set_halign(card, GTK_ALIGN_CENTER);
		if (app->wp_active_path && strcmp(p, app->wp_active_path) == 0) {
			gtk_widget_add_css_class(card, "wp-card-active");
		}

		GtkWidget *ov = gtk_overlay_new();
		gtk_widget_set_size_request(ov, 136, 136);
		gtk_widget_set_halign(ov, GTK_ALIGN_CENTER);
		gtk_widget_set_overflow(ov, GTK_OVERFLOW_HIDDEN);
		gtk_widget_add_css_class(ov, "wp-thumb-frame");

		GtkWidget *pic = gtk_picture_new();
		gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_COVER);
		gtk_widget_set_size_request(pic, 136, 136);
		gtk_overlay_set_child(GTK_OVERLAY(ov), pic);

		if (is_vid) {
			GtkWidget *badge = gtk_label_new("▶ MP4");
			gtk_widget_add_css_class(badge, "wp-mp4-badge");
			gtk_widget_set_halign(badge, GTK_ALIGN_END);
			gtk_widget_set_valign(badge, GTK_ALIGN_START);
			gtk_overlay_add_overlay(GTK_OVERLAY(ov), badge);
		}

		GtkWidget *lbl = gtk_label_new(fname);
		gtk_widget_add_css_class(lbl, "wp-name");
		gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
		gtk_label_set_max_width_chars(GTK_LABEL(lbl), 16);
		gtk_widget_set_halign(lbl, GTK_ALIGN_CENTER);

		gtk_box_append(GTK_BOX(card), ov);
		gtk_box_append(GTK_BOX(card), lbl);

		GtkWidget *fc = gtk_flow_box_child_new();
		gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(fc), card);
		g_object_set_data(G_OBJECT(fc), "wp-is-dir", GINT_TO_POINTER(0));
		g_object_set_data(G_OBJECT(fc), "wp-pic", pic);
		g_object_set_data_full(G_OBJECT(fc), "wp-path", g_strdup(p), g_free);
		g_object_set_data_full(G_OBJECT(fc), "wp-name-lower", g_utf8_strdown(fname, -1), g_free);
		gtk_flow_box_insert(GTK_FLOW_BOX(app->wp_flow_box), fc, -1);
	}

	if (files->len == 0) {
		g_ptr_array_free(files, TRUE);
	} else {
		struct wp_thumb_job *job = g_new0(struct wp_thumb_job, 1);
		job->app = app;
		job->gen = gen;
		job->idx_offset = dir_count;
		job->paths = files;
		GThread *th = g_thread_new("wp-thumbs", wp_thumb_worker, job);
		if (th) g_thread_unref(th);
	}
	app->wp_loaded = true;
}

static GtkWidget *build_wallpaper_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_add_css_class(page, "wp-page");
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_vexpand(page, TRUE);

	GtkWidget *search_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(search_bar, "wp-search-bar");

	app->wp_up_btn = gtk_button_new_with_label("←");
	gtk_widget_add_css_class(app->wp_up_btn, "wp-browse-btn");
	gtk_widget_set_tooltip_text(app->wp_up_btn, TR("返回上一级目录", "Parent folder"));
	g_signal_connect(app->wp_up_btn, "clicked", G_CALLBACK(on_wp_up_clicked), app);

	GtkWidget *title_lbl = gtk_label_new("Wallpaper");
	gtk_widget_add_css_class(title_lbl, "wp-search-title");

	app->wp_search_entry = gtk_entry_new();
	gtk_widget_set_hexpand(app->wp_search_entry, TRUE);
	gtk_widget_add_css_class(app->wp_search_entry, "wp-search-entry");
	gtk_entry_set_placeholder_text(GTK_ENTRY(app->wp_search_entry), "Search Wallpapers...");
	g_signal_connect(app->wp_search_entry, "changed", G_CALLBACK(on_wp_search_changed), app);
	g_signal_connect(app->wp_search_entry, "activate", G_CALLBACK(on_wp_search_activate), app);

	GtkWidget *home_btn = gtk_button_new_with_label("⌂");
	gtk_widget_add_css_class(home_btn, "wp-browse-btn");
	gtk_widget_set_tooltip_text(home_btn, TR("主目录", "Home folder"));
	g_signal_connect(home_btn, "clicked", G_CALLBACK(on_wp_home_clicked), app);

	GtkWidget *refresh_btn = gtk_button_new_with_label("↻");
	gtk_widget_add_css_class(refresh_btn, "wp-browse-btn");
	gtk_widget_set_tooltip_text(refresh_btn, TR("刷新当前目录", "Refresh folder"));
	g_signal_connect(refresh_btn, "clicked", G_CALLBACK(on_wp_refresh_clicked), app);

	gtk_box_append(GTK_BOX(search_bar), app->wp_up_btn);
	gtk_box_append(GTK_BOX(search_bar), title_lbl);
	gtk_box_append(GTK_BOX(search_bar), app->wp_search_entry);
	gtk_box_append(GTK_BOX(search_bar), home_btn);
	gtk_box_append(GTK_BOX(search_bar), refresh_btn);

	app->wp_flow_box = gtk_flow_box_new();
	gtk_widget_add_css_class(app->wp_flow_box, "wp-grid");
	gtk_widget_set_valign(app->wp_flow_box, GTK_ALIGN_START);
	gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(app->wp_flow_box), 4);
	gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(app->wp_flow_box), 4);
	gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(app->wp_flow_box), TRUE);
	gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(app->wp_flow_box), 10);
	gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(app->wp_flow_box), 12);
	gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(app->wp_flow_box), GTK_SELECTION_NONE);
	gtk_flow_box_set_activate_on_single_click(GTK_FLOW_BOX(app->wp_flow_box), TRUE);
	gtk_flow_box_set_filter_func(GTK_FLOW_BOX(app->wp_flow_box), wp_filter_func, app, NULL);
	g_signal_connect(app->wp_flow_box, "child-activated", G_CALLBACK(on_wp_child_activated), app);

	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(scroll, TRUE);
	gtk_widget_set_hexpand(scroll, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), app->wp_flow_box);

	gtk_box_append(GTK_BOX(page), search_bar);
	gtk_box_append(GTK_BOX(page), scroll);
	return page;
}

struct launcher_smooth_scroll {
	GtkWidget *sw;
	double target_y;
	double cur_y;
	gint64 last_us;
	guint tick_id;
};

static void launcher_smooth_scroll_free(gpointer data) {
	struct launcher_smooth_scroll *ss = data;
	if (ss->tick_id && ss->sw) {
		gtk_widget_remove_tick_callback(ss->sw, ss->tick_id);
		ss->tick_id = 0;
	}
	g_free(ss);
}

static gboolean on_launcher_smooth_tick(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
	(void)w;
	struct launcher_smooth_scroll *ss = data;
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ss->sw));
	if (!vadj) {
		ss->tick_id = 0;
		return G_SOURCE_REMOVE;
	}
	gint64 now_us = clock ? gdk_frame_clock_get_frame_time(clock) : g_get_monotonic_time();
	double dt = (ss->last_us > 0) ? (double)(now_us - ss->last_us) / 1e6 : 0.016;
	if (dt < 0.001) dt = 0.001;
	if (dt > 0.05) dt = 0.05;
	ss->last_us = now_us;

	double lower = gtk_adjustment_get_lower(vadj);
	double upper = gtk_adjustment_get_upper(vadj) - gtk_adjustment_get_page_size(vadj);
	if (upper < lower) upper = lower;
	if (ss->target_y < lower) ss->target_y = lower;
	if (ss->target_y > upper) ss->target_y = upper;

	double k = 1.0 - exp(-18.0 * dt);
	ss->cur_y += (ss->target_y - ss->cur_y) * k;
	if (fabs(ss->target_y - ss->cur_y) < 0.35) {
		ss->cur_y = ss->target_y;
		gtk_adjustment_set_value(vadj, ss->cur_y);
		ss->tick_id = 0;
		ss->last_us = 0;
		return G_SOURCE_REMOVE;
	}
	gtk_adjustment_set_value(vadj, ss->cur_y);
	return G_SOURCE_CONTINUE;
}

static gboolean on_launcher_smooth_scroll(GtkEventControllerScroll *ctrl,
		double dx, double dy, gpointer data) {
	(void)dx;
	struct launcher_smooth_scroll *ss = data;
	if (fabs(dy) < 1e-4) return FALSE;
	GdkScrollUnit unit = gtk_event_controller_scroll_get_unit(ctrl);
	if (unit != GDK_SCROLL_UNIT_WHEEL) {
		/* Let high-resolution touchpad scroll glide natively */
		return FALSE;
	}
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ss->sw));
	if (!vadj) return FALSE;
	double lower = gtk_adjustment_get_lower(vadj);
	double upper = gtk_adjustment_get_upper(vadj) - gtk_adjustment_get_page_size(vadj);
	if (upper < lower) upper = lower;
	if (ss->tick_id == 0) {
		ss->cur_y = gtk_adjustment_get_value(vadj);
		ss->target_y = ss->cur_y;
		ss->last_us = 0;
	}
	double step = 76.0;
	ss->target_y += dy * step;
	if (ss->target_y < lower) ss->target_y = lower;
	if (ss->target_y > upper) ss->target_y = upper;
	if (ss->tick_id == 0) {
		ss->tick_id = gtk_widget_add_tick_callback(ss->sw, on_launcher_smooth_tick, ss, NULL);
	}
	return TRUE;
}

static GtkWidget *build_launcher_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_set_hexpand(page, TRUE);

	GtkWidget *search_wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_add_css_class(search_wrap, "di-search-wrap");
	GtkWidget *search_ico = make_vector_icon(app, app->h_search, NULL, 14, ICON_ON_SURFACE_VAR);

	app->search_entry = gtk_entry_new();
	gtk_widget_set_hexpand(app->search_entry, TRUE);
	gtk_widget_add_css_class(app->search_entry, "di-search");
	gtk_entry_set_placeholder_text(GTK_ENTRY(app->search_entry), "Search…");
	g_signal_connect(app->search_entry, "changed", G_CALLBACK(on_search_changed), app);
	g_signal_connect(app->search_entry, "activate", G_CALLBACK(on_search_activate), app);
	gtk_box_append(GTK_BOX(search_wrap), search_ico);
	gtk_box_append(GTK_BOX(search_wrap), app->search_entry);

	GtkWidget *cat_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	const char *cat_labels[4] = {
		TR("⊞ 全部", "⊞ All"),
		TR(">_ 开发", ">_ Dev"),
		TR("◎ 影音", "◎ Media"),
		TR("⚙ 工具", "⚙ Tools")
	};
	const char *cat_keys[4] = {"", "dev", "net", "util"};
	for (int i = 0; i < 4; i++) {
		GtkWidget *cb = gtk_button_new_with_label(cat_labels[i]);
		gtk_widget_add_css_class(cb, "di-chip");
		if (i == 0) gtk_widget_add_css_class(cb, "di-chip-active");
		g_object_set_data(G_OBJECT(cb), "cat-key", (gpointer)cat_keys[i]);
		g_signal_connect(cb, "clicked", G_CALLBACK(on_cat_chip_clicked), app);
		app->cat_btns[i] = cb;
		gtk_box_append(GTK_BOX(cat_row), cb);
	}

	app->running_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_visible(app->running_box, FALSE);

	app->running_scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(app->running_scroll),
		GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
	gtk_scrolled_window_set_propagate_natural_width(
		GTK_SCROLLED_WINDOW(app->running_scroll), FALSE);
	gtk_scrolled_window_set_propagate_natural_height(
		GTK_SCROLLED_WINDOW(app->running_scroll), TRUE);
	gtk_widget_set_hexpand(app->running_scroll, TRUE);
	gtk_widget_set_size_request(app->running_scroll, 0, -1);
	gtk_widget_set_visible(app->running_scroll, FALSE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(app->running_scroll), app->running_box);

	app->flow_box = gtk_flow_box_new();
	gtk_widget_set_valign(app->flow_box, GTK_ALIGN_START);
	gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(app->flow_box), 1);
	gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(app->flow_box), 1);
	gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(app->flow_box), 0);
	gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(app->flow_box), 2);
	gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(app->flow_box), FALSE);
	gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(app->flow_box), GTK_SELECTION_SINGLE);
	gtk_flow_box_set_filter_func(GTK_FLOW_BOX(app->flow_box), launcher_filter_func, app, NULL);
	g_signal_connect(app->flow_box, "child-activated", G_CALLBACK(on_flow_child_activated), app);
	populate_launcher_apps(app);

	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(scroll, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_kinetic_scrolling(GTK_SCROLLED_WINDOW(scroll), TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), app->flow_box);
	{
		struct launcher_smooth_scroll *ss = g_new0(struct launcher_smooth_scroll, 1);
		ss->sw = scroll;
		g_object_set_data_full(G_OBJECT(scroll), "smooth-scroll", ss, launcher_smooth_scroll_free);
		GtkEventController *sc = gtk_event_controller_scroll_new(
			GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
		g_signal_connect(sc, "scroll", G_CALLBACK(on_launcher_smooth_scroll), ss);
		gtk_widget_add_controller(scroll, sc);
	}

	gtk_widget_set_visible(cat_row, FALSE);
	gtk_box_append(GTK_BOX(page), search_wrap);
	gtk_box_append(GTK_BOX(page), cat_row);
	gtk_box_append(GTK_BOX(page), app->running_scroll);
	gtk_box_append(GTK_BOX(page), scroll);
	return page;
}

static void on_wifi_rescan_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	refresh_network_bt_page(user_data, true);
}

static GtkWidget *build_connect_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_set_hexpand(page, TRUE);

	app->conn_sub_stack = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(app->conn_sub_stack),
		GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
	gtk_stack_set_transition_duration(GTK_STACK(app->conn_sub_stack), 110);
	gtk_widget_set_vexpand(app->conn_sub_stack, TRUE);

	/* Network Tab: Wired Ethernet + Wi-Fi separated */
	GtkWidget *wtab = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);

	GtkWidget *eth_card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_add_css_class(eth_card, "di-tonal-card");
	GtkWidget *etxt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(etxt, TRUE);
	gtk_widget_set_valign(etxt, GTK_ALIGN_CENTER);
	GtkWidget *eth_hdr = gtk_label_new(TR("有线网口", "Ethernet"));
	gtk_widget_set_halign(eth_hdr, GTK_ALIGN_START);
	gtk_widget_add_css_class(eth_hdr, "di-subtitle");
	GtkWidget *eth_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	app->net_status_lbl = gtk_label_new("--");
	gtk_widget_set_halign(app->net_status_lbl, GTK_ALIGN_START);
	gtk_label_set_ellipsize(GTK_LABEL(app->net_status_lbl), PANGO_ELLIPSIZE_END);
	gtk_widget_add_css_class(app->net_status_lbl, "di-title");
	app->net_detail_lbl = gtk_label_new("--");
	gtk_widget_set_halign(app->net_detail_lbl, GTK_ALIGN_START);
	gtk_widget_add_css_class(app->net_detail_lbl, "di-subtitle");
	gtk_box_append(GTK_BOX(eth_row), app->net_status_lbl);
	gtk_box_append(GTK_BOX(eth_row), app->net_detail_lbl);
	gtk_box_append(GTK_BOX(etxt), eth_hdr);
	gtk_box_append(GTK_BOX(etxt), eth_row);
	gtk_box_append(GTK_BOX(eth_card), etxt);

	GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_add_css_class(hero, "di-tonal-card");

	GtkWidget *wbadge = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(wbadge, "di-badge-circle");
	gtk_widget_set_halign(wbadge, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(wbadge, GTK_ALIGN_CENTER);
	GtkWidget *wico = make_vector_icon(app, app->h_wifi, NULL, 18, ICON_ON_PRIMARY_CONT);
	gtk_widget_set_hexpand(wico, TRUE);
	gtk_box_append(GTK_BOX(wbadge), wico);

	GtkWidget *wtxt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(wtxt, TRUE);
	gtk_widget_set_valign(wtxt, GTK_ALIGN_CENTER);
	GtkWidget *wtitle = gtk_label_new("Wi-Fi");
	gtk_widget_set_halign(wtitle, GTK_ALIGN_START);
	gtk_widget_add_css_class(wtitle, "di-title");
	app->net_wifi_detail_lbl = gtk_label_new("--");
	gtk_widget_set_halign(app->net_wifi_detail_lbl, GTK_ALIGN_START);
	gtk_widget_add_css_class(app->net_wifi_detail_lbl, "di-subtitle");
	gtk_box_append(GTK_BOX(wtxt), wtitle);
	gtk_box_append(GTK_BOX(wtxt), app->net_wifi_detail_lbl);

	GtkWidget *scan_btn = gtk_button_new();
	gtk_widget_add_css_class(scan_btn, "di-icon-btn");
	gtk_button_set_child(GTK_BUTTON(scan_btn),
		make_vector_icon(app, NULL, SVG_REFRESH, 15, ICON_ON_SURFACE));
	g_signal_connect(scan_btn, "clicked", G_CALLBACK(on_wifi_rescan_clicked), app);

	app->net_wifi_sw = gtk_switch_new();
	gtk_widget_set_valign(app->net_wifi_sw, GTK_ALIGN_CENTER);
	g_signal_connect(app->net_wifi_sw, "notify::active", G_CALLBACK(on_wifi_switch_toggled), app);

	gtk_box_append(GTK_BOX(hero), wbadge);
	gtk_box_append(GTK_BOX(hero), wtxt);
	gtk_box_append(GTK_BOX(hero), scan_btn);
	gtk_box_append(GTK_BOX(hero), app->net_wifi_sw);

	app->net_wifi_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
	GtkWidget *wscroll = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(wscroll, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(wscroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(wscroll), app->net_wifi_list);

	app->net_wifi_status_lbl = gtk_label_new("");
	gtk_widget_set_halign(app->net_wifi_status_lbl, GTK_ALIGN_START);
	gtk_label_set_ellipsize(GTK_LABEL(app->net_wifi_status_lbl), PANGO_ELLIPSIZE_END);
	gtk_widget_add_css_class(app->net_wifi_status_lbl, "di-subtitle");
	gtk_widget_set_margin_start(app->net_wifi_status_lbl, 4);
	gtk_widget_set_visible(app->net_wifi_status_lbl, FALSE);

	app->net_wifi_pw_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_add_css_class(app->net_wifi_pw_box, "di-tonal-card");
	gtk_widget_set_visible(app->net_wifi_pw_box, FALSE);

	GtkWidget *pw_head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	app->net_wifi_pw_title = gtk_label_new("");
	gtk_widget_set_hexpand(app->net_wifi_pw_title, TRUE);
	gtk_widget_set_halign(app->net_wifi_pw_title, GTK_ALIGN_START);
	gtk_label_set_ellipsize(GTK_LABEL(app->net_wifi_pw_title), PANGO_ELLIPSIZE_END);
	gtk_widget_add_css_class(app->net_wifi_pw_title, "di-subtitle");

	GtkWidget *pw_cancel = gtk_button_new_with_label("✕");
	gtk_widget_add_css_class(pw_cancel, "di-chip");
	gtk_widget_set_cursor_from_name(pw_cancel, "pointer");
	g_signal_connect(pw_cancel, "clicked", G_CALLBACK(on_wifi_pw_cancel), app);
	gtk_box_append(GTK_BOX(pw_head), app->net_wifi_pw_title);
	gtk_box_append(GTK_BOX(pw_head), pw_cancel);

	GtkWidget *pw_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget *pw_wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_hexpand(pw_wrap, TRUE);
	gtk_widget_add_css_class(pw_wrap, "di-search-wrap");

	app->net_wifi_pw_entry = gtk_entry_new();
	gtk_widget_set_hexpand(app->net_wifi_pw_entry, TRUE);
	gtk_widget_add_css_class(app->net_wifi_pw_entry, "di-search");
	gtk_entry_set_visibility(GTK_ENTRY(app->net_wifi_pw_entry), FALSE);
	gtk_entry_set_invisible_char(GTK_ENTRY(app->net_wifi_pw_entry), 0x2022);
	gtk_entry_set_placeholder_text(GTK_ENTRY(app->net_wifi_pw_entry),
		TR("输入 Wi-Fi 密码…", "Wi-Fi password…"));
	g_signal_connect(app->net_wifi_pw_entry, "activate", G_CALLBACK(on_wifi_pw_submit), app);
	gtk_box_append(GTK_BOX(pw_wrap), app->net_wifi_pw_entry);

	app->net_wifi_pw_btn = gtk_button_new_with_label(TR("连接", "Join"));
	gtk_widget_add_css_class(app->net_wifi_pw_btn, "di-chip");
	gtk_widget_add_css_class(app->net_wifi_pw_btn, "di-chip-active");
	gtk_widget_set_cursor_from_name(app->net_wifi_pw_btn, "pointer");
	g_signal_connect(app->net_wifi_pw_btn, "clicked", G_CALLBACK(on_wifi_pw_submit), app);

	gtk_box_append(GTK_BOX(pw_row), pw_wrap);
	gtk_box_append(GTK_BOX(pw_row), app->net_wifi_pw_btn);
	gtk_box_append(GTK_BOX(app->net_wifi_pw_box), pw_head);
	gtk_box_append(GTK_BOX(app->net_wifi_pw_box), pw_row);

	gtk_box_append(GTK_BOX(wtab), eth_card);
	gtk_box_append(GTK_BOX(wtab), hero);
	gtk_box_append(GTK_BOX(wtab), app->net_wifi_status_lbl);
	gtk_box_append(GTK_BOX(wtab), app->net_wifi_pw_box);
	gtk_box_append(GTK_BOX(wtab), wscroll);

	/* Bluetooth Tab */
	GtkWidget *btab = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	GtkWidget *bhero = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_add_css_class(bhero, "di-tonal-card");
	GtkWidget *bbadge = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(bbadge, "di-badge-circle");
	gtk_widget_set_valign(bbadge, GTK_ALIGN_CENTER);
	GtkWidget *bico = make_vector_icon(app, app->h_bt, NULL, 16, ICON_ON_PRIMARY_CONT);
	gtk_widget_set_hexpand(bico, TRUE);
	gtk_box_append(GTK_BOX(bbadge), bico);

	GtkWidget *btxt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(btxt, TRUE);
	GtkWidget *blbl = gtk_label_new(TR("蓝牙", "Bluetooth"));
	gtk_widget_set_halign(blbl, GTK_ALIGN_START);
	gtk_widget_add_css_class(blbl, "di-title");
	app->bt_detail_lbl = gtk_label_new("--");
	gtk_widget_set_halign(app->bt_detail_lbl, GTK_ALIGN_START);
	gtk_widget_add_css_class(app->bt_detail_lbl, "di-subtitle");
	gtk_box_append(GTK_BOX(btxt), blbl);
	gtk_box_append(GTK_BOX(btxt), app->bt_detail_lbl);

	GtkWidget *bt_scan_btn = gtk_button_new();
	gtk_widget_add_css_class(bt_scan_btn, "di-icon-btn");
	gtk_widget_set_cursor_from_name(bt_scan_btn, "pointer");
	gtk_button_set_child(GTK_BUTTON(bt_scan_btn),
		make_vector_icon(app, NULL, SVG_REFRESH, 15, ICON_ON_SURFACE));
	g_signal_connect(bt_scan_btn, "clicked", G_CALLBACK(on_bt_scan_clicked), app);

	app->bt_sw = gtk_switch_new();
	gtk_widget_set_valign(app->bt_sw, GTK_ALIGN_CENTER);
	g_signal_connect(app->bt_sw, "notify::active", G_CALLBACK(on_bt_switch_toggled), app);
	gtk_box_append(GTK_BOX(bhero), bbadge);
	gtk_box_append(GTK_BOX(bhero), btxt);
	gtk_box_append(GTK_BOX(bhero), bt_scan_btn);
	gtk_box_append(GTK_BOX(bhero), app->bt_sw);

	app->bt_status_lbl = gtk_label_new("");
	gtk_widget_set_halign(app->bt_status_lbl, GTK_ALIGN_START);
	gtk_label_set_ellipsize(GTK_LABEL(app->bt_status_lbl), PANGO_ELLIPSIZE_END);
	gtk_widget_add_css_class(app->bt_status_lbl, "di-subtitle");
	gtk_widget_set_margin_start(app->bt_status_lbl, 4);
	gtk_widget_set_visible(app->bt_status_lbl, FALSE);

	app->bt_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
	GtkWidget *bscroll = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(bscroll, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(bscroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(bscroll), app->bt_list);
	gtk_box_append(GTK_BOX(btab), bhero);
	gtk_box_append(GTK_BOX(btab), app->bt_status_lbl);
	gtk_box_append(GTK_BOX(btab), bscroll);

	/* Wrap Wi-Fi list in radial hub / list stack */
	app->conn_wifi_mode_stack = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(app->conn_wifi_mode_stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(app->conn_wifi_mode_stack), 100);
	GtkWidget *whub_ov = gtk_overlay_new();
	app->conn_wifi_hub_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->conn_wifi_hub_area, TRUE);
	gtk_widget_set_vexpand(app->conn_wifi_hub_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->conn_wifi_hub_area), on_radial_wifi_draw, app, NULL);
	{
		GtkGesture *wdrag = gtk_gesture_drag_new();
		gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(wdrag), GDK_BUTTON_PRIMARY);
		g_signal_connect(wdrag, "drag-begin", G_CALLBACK(on_wifi_orbit_drag_begin), app);
		g_signal_connect(wdrag, "drag-update", G_CALLBACK(on_wifi_orbit_drag_update), app);
		g_signal_connect(wdrag, "drag-end", G_CALLBACK(on_wifi_orbit_drag_end), app);
		gtk_widget_add_controller(app->conn_wifi_hub_area, GTK_EVENT_CONTROLLER(wdrag));
		GtkEventController *wscroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
		g_signal_connect(wscroll, "scroll", G_CALLBACK(on_wifi_orbit_scroll), app);
		gtk_widget_add_controller(app->conn_wifi_hub_area, wscroll);
	}
	gtk_overlay_set_child(GTK_OVERLAY(whub_ov), app->conn_wifi_hub_area);
	GtkWidget *wlist_btn = gtk_button_new_with_label(TR("扫描 / 列表", "Scan List"));
	gtk_widget_add_css_class(wlist_btn, "di-chip");
	gtk_widget_set_halign(wlist_btn, GTK_ALIGN_END);
	gtk_widget_set_valign(wlist_btn, GTK_ALIGN_START);
	gtk_widget_set_margin_top(wlist_btn, 10);
	gtk_widget_set_margin_end(wlist_btn, 10);
	g_signal_connect(wlist_btn, "clicked", G_CALLBACK(on_conn_toggle_wifi_list), app);
	gtk_overlay_add_overlay(GTK_OVERLAY(whub_ov), wlist_btn);
	GtkWidget *wback_btn = gtk_button_new_with_label(TR("← 返回节点图", "← Hub View"));
	gtk_widget_add_css_class(wback_btn, "di-chip");
	gtk_widget_set_halign(wback_btn, GTK_ALIGN_START);
	g_signal_connect(wback_btn, "clicked", G_CALLBACK(on_conn_toggle_wifi_list), app);
	gtk_box_prepend(GTK_BOX(wtab), wback_btn);
	gtk_stack_add_named(GTK_STACK(app->conn_wifi_mode_stack), whub_ov, "hub");
	gtk_stack_add_named(GTK_STACK(app->conn_wifi_mode_stack), wtab, "list");

	/* Wrap Bluetooth list in radial hub / list stack */
	app->conn_bt_mode_stack = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(app->conn_bt_mode_stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(app->conn_bt_mode_stack), 100);
	GtkWidget *bhub_ov = gtk_overlay_new();
	app->conn_bt_hub_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->conn_bt_hub_area, TRUE);
	gtk_widget_set_vexpand(app->conn_bt_hub_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->conn_bt_hub_area), on_radial_bt_draw, app, NULL);
	{
		GtkGesture *bdrag = gtk_gesture_drag_new();
		gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(bdrag), GDK_BUTTON_PRIMARY);
		g_signal_connect(bdrag, "drag-begin", G_CALLBACK(on_bt_orbit_drag_begin), app);
		g_signal_connect(bdrag, "drag-update", G_CALLBACK(on_bt_orbit_drag_update), app);
		g_signal_connect(bdrag, "drag-end", G_CALLBACK(on_bt_orbit_drag_end), app);
		gtk_widget_add_controller(app->conn_bt_hub_area, GTK_EVENT_CONTROLLER(bdrag));
		GtkEventController *bscroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
		g_signal_connect(bscroll, "scroll", G_CALLBACK(on_bt_orbit_scroll), app);
		gtk_widget_add_controller(app->conn_bt_hub_area, bscroll);
	}
	gtk_overlay_set_child(GTK_OVERLAY(bhub_ov), app->conn_bt_hub_area);
	GtkWidget *blist_btn = gtk_button_new_with_label(TR("扫描 / 列表", "Scan List"));
	gtk_widget_add_css_class(blist_btn, "di-chip");
	gtk_widget_set_halign(blist_btn, GTK_ALIGN_END);
	gtk_widget_set_valign(blist_btn, GTK_ALIGN_START);
	gtk_widget_set_margin_top(blist_btn, 10);
	gtk_widget_set_margin_end(blist_btn, 10);
	g_signal_connect(blist_btn, "clicked", G_CALLBACK(on_conn_toggle_bt_list), app);
	gtk_overlay_add_overlay(GTK_OVERLAY(bhub_ov), blist_btn);
	GtkWidget *bback_btn = gtk_button_new_with_label(TR("← 返回节点图", "← Hub View"));
	gtk_widget_add_css_class(bback_btn, "di-chip");
	gtk_widget_set_halign(bback_btn, GTK_ALIGN_START);
	g_signal_connect(bback_btn, "clicked", G_CALLBACK(on_conn_toggle_bt_list), app);
	gtk_box_prepend(GTK_BOX(btab), bback_btn);
	gtk_stack_add_named(GTK_STACK(app->conn_bt_mode_stack), bhub_ov, "hub");
	gtk_stack_add_named(GTK_STACK(app->conn_bt_mode_stack), btab, "list");

	gtk_stack_add_named(GTK_STACK(app->conn_sub_stack), app->conn_wifi_mode_stack, "wifi");
	gtk_stack_add_named(GTK_STACK(app->conn_sub_stack), app->conn_bt_mode_stack, "bt");

	/* Bottom centered pill switcher + bottom-right radio power circle */
	GtkWidget *bot_bar = gtk_center_box_new();
	GtkWidget *seg_wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(seg_wrap, "conn-seg-wrap");
	app->conn_seg_wifi = gtk_button_new_with_label("Wi-Fi");
	app->conn_seg_bt = gtk_button_new_with_label(TR("蓝牙", "Bluetooth"));
	gtk_widget_add_css_class(app->conn_seg_wifi, "di-chip");
	gtk_widget_add_css_class(app->conn_seg_wifi, "di-chip-active");
	gtk_widget_add_css_class(app->conn_seg_bt, "di-chip");
	gtk_widget_set_size_request(app->conn_seg_wifi, 118, -1);
	gtk_widget_set_size_request(app->conn_seg_bt, 118, -1);
	g_signal_connect(app->conn_seg_wifi, "clicked", G_CALLBACK(on_conn_seg_wifi_clicked), app);
	g_signal_connect(app->conn_seg_bt, "clicked", G_CALLBACK(on_conn_seg_bt_clicked), app);
	gtk_box_append(GTK_BOX(seg_wrap), app->conn_seg_wifi);
	gtk_box_append(GTK_BOX(seg_wrap), app->conn_seg_bt);

	app->conn_pwr_btn = gtk_button_new();
	gtk_widget_add_css_class(app->conn_pwr_btn, "conn-pwr-btn");
	gtk_button_set_child(GTK_BUTTON(app->conn_pwr_btn),
		make_vector_icon(app, NULL, SVG_PWR_BOLD, 16, ICON_ON_PRIMARY));
	g_signal_connect(app->conn_pwr_btn, "clicked", G_CALLBACK(on_conn_pwr_clicked), app);

	gtk_center_box_set_center_widget(GTK_CENTER_BOX(bot_bar), seg_wrap);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(bot_bar), app->conn_pwr_btn);

	gtk_box_append(GTK_BOX(page), app->conn_sub_stack);
	gtk_box_append(GTK_BOX(page), bot_bar);
	return page;
}

static GtkWidget *build_audio_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_add_css_class(page, "audio-cc-page");
	gtk_widget_set_hexpand(page, TRUE);

	/* Header row: mute icon + title on left, percentage + mic button on right */
	GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_valign(top, GTK_ALIGN_CENTER);

	app->audio_mute_btn = gtk_button_new();
	gtk_widget_add_css_class(app->audio_mute_btn, "di-icon-btn");
	gtk_widget_add_css_class(app->audio_mute_btn, "audio-cc-icon-btn");
	gtk_widget_set_focus_on_click(app->audio_mute_btn, FALSE);
	app->audio_mute_img = make_vector_icon(app, NULL, NULL, 15, ICON_VOL_MUTE);
	gtk_button_set_child(GTK_BUTTON(app->audio_mute_btn), app->audio_mute_img);
	g_signal_connect(app->audio_mute_btn, "clicked", G_CALLBACK(on_audio_mute_clicked), app);

	GtkWidget *title = gtk_label_new(TR("音量", "Volume"));
	gtk_widget_add_css_class(title, "audio-cc-title");
	gtk_widget_set_hexpand(title, TRUE);
	gtk_widget_set_halign(title, GTK_ALIGN_START);

	app->audio_pct_lbl = gtk_label_new("--%");
	gtk_widget_add_css_class(app->audio_pct_lbl, "audio-cc-pct");
	gtk_widget_set_halign(app->audio_pct_lbl, GTK_ALIGN_END);

	app->audio_mic_btn = gtk_button_new();
	gtk_widget_add_css_class(app->audio_mic_btn, "di-icon-btn");
	gtk_widget_add_css_class(app->audio_mic_btn, "audio-cc-icon-btn");
	gtk_widget_set_focus_on_click(app->audio_mic_btn, FALSE);
	gtk_button_set_child(GTK_BUTTON(app->audio_mic_btn),
		make_vector_icon(app, NULL, SVG_MIC, 14, ICON_ON_SURFACE));
	g_signal_connect(app->audio_mic_btn, "clicked", G_CALLBACK(on_audio_mic_clicked), app);

	gtk_box_append(GTK_BOX(top), app->audio_mute_btn);
	gtk_box_append(GTK_BOX(top), title);
	gtk_box_append(GTK_BOX(top), app->audio_pct_lbl);
	gtk_box_append(GTK_BOX(top), app->audio_mic_btn);

	/* Thumb-less capsule volume slider */
	app->audio_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 150.0, 1.0);
	gtk_scale_set_draw_value(GTK_SCALE(app->audio_scale), FALSE);
	gtk_widget_add_css_class(app->audio_scale, "audio-cc-scale");
	gtk_widget_set_hexpand(app->audio_scale, TRUE);
	g_signal_connect(app->audio_scale, "value-changed", G_CALLBACK(on_audio_scale_changed), app);

	/* Compact segmented output switcher */
	app->audio_sinks_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_add_css_class(app->audio_sinks_box, "di-seg-wrap");
	gtk_widget_add_css_class(app->audio_sinks_box, "audio-cc-sinks");
	gtk_widget_set_hexpand(app->audio_sinks_box, TRUE);

	gtk_box_append(GTK_BOX(page), top);
	gtk_box_append(GTK_BOX(page), app->audio_scale);
	gtk_box_append(GTK_BOX(page), app->audio_sinks_box);
	return page;
}

static void cairo_rrect(cairo_t *cr, double x, double y, double w, double h, double r);

/* --- Vinyl Turntable Player (ported from gemini-code-1.c) --- */

static void vinyl_draw_fallback_cover(cairo_t *cr, double r) {
	cairo_pattern_t *bg = cairo_pattern_create_linear(-r, -r, r, r);
	cairo_pattern_add_color_stop_rgb(bg, 0.0, 0.08, 0.24, 0.36);
	cairo_pattern_add_color_stop_rgb(bg, 0.5, 0.14, 0.36, 0.54);
	cairo_pattern_add_color_stop_rgb(bg, 1.0, 0.05, 0.10, 0.18);
	cairo_set_source(cr, bg);
	cairo_arc(cr, 0, 0, r, 0, 2.0 * G_PI);
	cairo_fill(cr);
	cairo_pattern_destroy(bg);

	cairo_pattern_t *glow = cairo_pattern_create_radial(r * 0.15, -r * 0.2, 2.0,
		r * 0.1, -r * 0.1, r * 0.85);
	cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.58, 0.78, 0.96, 0.85);
	cairo_pattern_add_color_stop_rgba(glow, 0.45, 0.24, 0.48, 0.72, 0.45);
	cairo_pattern_add_color_stop_rgba(glow, 1.0, 0.04, 0.10, 0.18, 0.0);
	cairo_set_source(cr, glow);
	cairo_arc(cr, 0, 0, r, 0, 2.0 * G_PI);
	cairo_fill(cr);
	cairo_pattern_destroy(glow);

	cairo_set_source_rgba(cr, 0.03, 0.06, 0.12, 0.78);
	cairo_move_to(cr, -r, r * 0.35);
	cairo_line_to(cr, -r * 0.4, -r * 0.05);
	cairo_line_to(cr, -r * 0.05, r * 0.22);
	cairo_line_to(cr, r * 0.42, -r * 0.18);
	cairo_line_to(cr, r, r * 0.30);
	cairo_line_to(cr, r, r);
	cairo_line_to(cr, -r, r);
	cairo_close_path(cr);
	cairo_fill(cr);

	cairo_set_source_rgba(cr, 0.88, 0.93, 1.0, 0.72);
	cairo_arc(cr, r * 0.04, r * 0.12, r * 0.14, 0, 2.0 * G_PI);
	cairo_fill(cr);
	cairo_set_source_rgba(cr, 0.12, 0.16, 0.26, 0.9);
	cairo_arc(cr, r * 0.02, r * 0.18, r * 0.09, 0, 2.0 * G_PI);
	cairo_fill(cr);
}

static void vinyl_draw_disc(cairo_t *cr, struct bar_app *app, double cx, double cy, double outer_r) {
	/* Multi-layer soft drop shadow under LP */
	cairo_save(cr);
	cairo_pattern_t *sh_outer = cairo_pattern_create_radial(cx, cy + 5.5, outer_r * 0.65,
		cx, cy + 5.5, outer_r + 16.0);
	cairo_pattern_add_color_stop_rgba(sh_outer, 0.0, 0.0, 0.0, 0.0, 0.58);
	cairo_pattern_add_color_stop_rgba(sh_outer, 0.72, 0.0, 0.0, 0.0, 0.34);
	cairo_pattern_add_color_stop_rgba(sh_outer, 1.0, 0.0, 0.0, 0.0, 0.0);
	cairo_set_source(cr, sh_outer);
	cairo_arc(cr, cx, cy + 5.5, outer_r + 16.0, 0.0, 2.0 * G_PI);
	cairo_fill(cr);
	cairo_pattern_destroy(sh_outer);
	cairo_restore(cr);

	/* Deep matte black vinyl body */
	double cover_r = outer_r * 0.62;
	cairo_pattern_t *disc = cairo_pattern_create_radial(cx, cy, cover_r * 0.92, cx, cy, outer_r);
	cairo_pattern_add_color_stop_rgb(disc, 0.0, 0.025, 0.028, 0.032);
	cairo_pattern_add_color_stop_rgb(disc, 0.25, 0.055, 0.058, 0.065);
	cairo_pattern_add_color_stop_rgb(disc, 0.62, 0.035, 0.038, 0.045);
	cairo_pattern_add_color_stop_rgb(disc, 0.88, 0.065, 0.068, 0.075);
	cairo_pattern_add_color_stop_rgb(disc, 0.97, 0.020, 0.022, 0.026);
	cairo_pattern_add_color_stop_rgb(disc, 1.0, 0.16, 0.18, 0.21);
	cairo_set_source(cr, disc);
	cairo_arc(cr, cx, cy, outer_r, 0.0, 2.0 * G_PI);
	cairo_fill(cr);
	cairo_pattern_destroy(disc);

	/* Dense realistic micro-grooves with subtle track bands */
	cairo_set_line_width(cr, 0.55);
	for (double r = cover_r + 5.5; r < outer_r - 2.0; r += 1.55) {
		double t = (r - cover_r) / (outer_r - cover_r);
		double band = (fabs(t - 0.34) < 0.025 || fabs(t - 0.68) < 0.025) ? 0.02 : 0.0;
		double alpha = (fmod(r, 4.65) < 1.55) ? 0.105 : 0.042;
		alpha += band * 1.4;
		if (alpha > 0.14) alpha = 0.14;
		cairo_set_source_rgba(cr, 0.86, 0.92, 0.98, alpha);
		cairo_arc(cr, cx, cy, r, 0.0, 2.0 * G_PI);
		cairo_stroke(cr);
	}

	/* Rotating center album artwork (clean, no hole covering face) */
	cairo_save(cr);
	cairo_translate(cr, cx, cy);
	cairo_rotate(cr, app->vinyl_angle);
	cairo_arc(cr, 0.0, 0.0, cover_r, 0.0, 2.0 * G_PI);
	cairo_clip(cr);
	if (app->media_art_tex) {
		GdkTexture *tex = app->media_art_tex;
		int tw = gdk_texture_get_width(tex);
		int th = gdk_texture_get_height(tex);
		if (tw > 0 && th > 0) {
			cairo_surface_t *cs = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, tw, th);
			if (cs) {
				gdk_texture_download(tex,
					cairo_image_surface_get_data(cs),
					(gsize)cairo_image_surface_get_stride(cs));
				cairo_surface_mark_dirty(cs);
				double sc = fmax((cover_r * 2.0) / (double)tw, (cover_r * 2.0) / (double)th);
				cairo_scale(cr, sc, sc);
				cairo_set_source_surface(cr, cs, -(double)tw * 0.5, -(double)th * 0.5);
				cairo_paint(cr);
				cairo_surface_destroy(cs);
			}
		}
	} else {
		vinyl_draw_fallback_cover(cr, cover_r);
	}
	cairo_restore(cr);

	/* Inner dark beveled dead-wax ring around cover */
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.72);
	cairo_set_line_width(cr, 2.2);
	cairo_arc(cr, cx, cy, cover_r + 0.5, 0.0, 2.0 * G_PI);
	cairo_stroke(cr);

	/* Outer glossy rim highlight */
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.14);
	cairo_set_line_width(cr, 0.9);
	cairo_arc(cr, cx, cy, outer_r - 0.5, 0.0, 2.0 * G_PI);
	cairo_stroke(cr);
}

/* Photorealistic S-curved metallic tonearm matching the reference screenshot */
static void vinyl_draw_tonearm(cairo_t *cr, double px, double py, double arm_progress) {
	double rest_angle = -0.14;
	double play_angle =  0.22;
	double angle = rest_angle + (play_angle - rest_angle) * arm_progress;

	cairo_save(cr);
	cairo_translate(cr, px, py);

	/* Base ambient drop shadow */
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.45);
	cairo_arc(cr, 0.5, 2.5, 13.8, 0.0, 2.0 * G_PI);
	cairo_fill(cr);

	/* Dark outer gimbal housing */
	cairo_pattern_t *ring = cairo_pattern_create_radial(-3.0, -3.5, 2.0, 0.0, 0.0, 12.8);
	cairo_pattern_add_color_stop_rgb(ring, 0.0, 0.28, 0.31, 0.35);
	cairo_pattern_add_color_stop_rgb(ring, 0.65, 0.11, 0.12, 0.14);
	cairo_pattern_add_color_stop_rgb(ring, 1.0, 0.05, 0.06, 0.07);
	cairo_set_source(cr, ring);
	cairo_arc(cr, 0.0, 0.0, 12.8, 0.0, 2.0 * G_PI);
	cairo_fill(cr);
	cairo_pattern_destroy(ring);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.18);
	cairo_set_line_width(cr, 0.8);
	cairo_arc(cr, 0.0, 0.0, 12.4, 0.0, 2.0 * G_PI);
	cairo_stroke(cr);

	/* Rotating arm assembly */
	cairo_save(cr);
	cairo_rotate(cr, angle);

	/* Rear brushed silver counterweight cylinder */
	cairo_pattern_t *cw = cairo_pattern_create_linear(-5.0, -21.0, 5.0, -21.0);
	cairo_pattern_add_color_stop_rgb(cw, 0.0, 0.34, 0.37, 0.40);
	cairo_pattern_add_color_stop_rgb(cw, 0.32, 0.94, 0.96, 0.98);
	cairo_pattern_add_color_stop_rgb(cw, 0.65, 0.56, 0.60, 0.64);
	cairo_pattern_add_color_stop_rgb(cw, 1.0, 0.24, 0.27, 0.30);
	cairo_set_source(cr, cw);
	cairo_rrect(cr, -4.8, -22.5, 9.6, 10.5, 2.0);
	cairo_fill(cr);
	cairo_pattern_destroy(cw);
	/* Subtle counterweight collar grooves */
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.35);
	cairo_set_line_width(cr, 0.8);
	cairo_move_to(cr, -4.8, -19.2);
	cairo_line_to(cr, 4.8, -19.2);
	cairo_stroke(cr);

	/* S-curve path helper via cubic Bezier */
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

	/* Layer 1: Soft offset drop shadow */
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.44);
	cairo_set_line_width(cr, 4.2);
	cairo_move_to(cr, 1.8, -9.0);
	cairo_curve_to(cr, 2.8, 22.0, 8.8, 36.0, 2.8, 56.0);
	cairo_curve_to(cr, -0.4, 65.5, -5.2, 70.5, -7.2, 74.0);
	cairo_stroke(cr);

	/* Layer 2: Dark steel edge outline */
	cairo_set_source_rgb(cr, 0.22, 0.25, 0.29);
	cairo_set_line_width(cr, 3.8);
	cairo_move_to(cr, 0.0, -12.0);
	cairo_curve_to(cr, 1.0, 20.0, 7.0, 34.0, 1.0, 54.0);
	cairo_curve_to(cr, -2.2, 63.5, -7.0, 68.5, -9.0, 72.0);
	cairo_stroke(cr);

	/* Layer 3: Brushed silver core */
	cairo_pattern_t *metal = cairo_pattern_create_linear(-4.0, 0.0, 6.0, 0.0);
	cairo_pattern_add_color_stop_rgb(metal, 0.0, 0.48, 0.52, 0.56);
	cairo_pattern_add_color_stop_rgb(metal, 0.45, 0.96, 0.97, 0.99);
	cairo_pattern_add_color_stop_rgb(metal, 1.0, 0.36, 0.40, 0.44);
	cairo_set_source(cr, metal);
	cairo_set_line_width(cr, 2.5);
	cairo_move_to(cr, 0.0, -12.0);
	cairo_curve_to(cr, 1.0, 20.0, 7.0, 34.0, 1.0, 54.0);
	cairo_curve_to(cr, -2.2, 63.5, -7.0, 68.5, -9.0, 72.0);
	cairo_stroke(cr);
	cairo_pattern_destroy(metal);

	/* Layer 4: Thin specular white ridge along curve */
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.85);
	cairo_set_line_width(cr, 0.9);
	cairo_move_to(cr, -0.5, -11.0);
	cairo_curve_to(cr, 0.5, 20.0, 6.3, 34.0, 0.3, 54.0);
	cairo_curve_to(cr, -2.7, 63.5, -7.5, 68.5, -9.5, 72.0);
	cairo_stroke(cr);

	/* Detailed matte-black angled headshell + screws + finger lift */
	cairo_save(cr);
	cairo_translate(cr, -9.4, 72.5);
	cairo_rotate(cr, 0.46);
	/* Headshell shadow */
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.48);
	cairo_rrect(cr, -3.4, -1.0, 8.8, 17.5, 1.8);
	cairo_fill(cr);
	/* Headshell body */
	cairo_set_source_rgb(cr, 0.08, 0.09, 0.11);
	cairo_rrect(cr, -4.4, -2.5, 8.8, 17.5, 1.8);
	cairo_fill(cr);
	cairo_set_source_rgba(cr, 0.72, 0.76, 0.82, 0.38);
	cairo_set_line_width(cr, 0.7);
	cairo_stroke(cr);
	/* Two tiny silver cartridge mounting screws */
	cairo_set_source_rgba(cr, 0.85, 0.88, 0.92, 0.85);
	cairo_arc(cr, -1.8, 5.5, 0.9, 0.0, 2.0 * G_PI);
	cairo_arc(cr, 1.8, 5.5, 0.9, 0.0, 2.0 * G_PI);
	cairo_fill(cr);
	/* Tiny metallic collar ring at neck */
	cairo_set_source_rgba(cr, 0.76, 0.80, 0.84, 0.90);
	cairo_rrect(cr, -2.6, -4.2, 5.2, 2.4, 0.8);
	cairo_fill(cr);
	/* Delicate side finger-lift tab */
	cairo_set_source_rgba(cr, 0.65, 0.69, 0.74, 0.82);
	cairo_set_line_width(cr, 1.2);
	cairo_move_to(cr, 4.2, 3.0);
	cairo_line_to(cr, 7.6, 5.2);
	cairo_stroke(cr);
	cairo_restore(cr);

	cairo_restore(cr);

	/* Center brushed silver machined aluminum gimbal cap */
	cairo_pattern_t *cap = cairo_pattern_create_linear(-6.0, -6.0, 6.0, 6.0);
	cairo_pattern_add_color_stop_rgb(cap, 0.0, 0.94, 0.96, 0.98);
	cairo_pattern_add_color_stop_rgb(cap, 0.35, 0.56, 0.60, 0.64);
	cairo_pattern_add_color_stop_rgb(cap, 0.55, 0.92, 0.94, 0.96);
	cairo_pattern_add_color_stop_rgb(cap, 1.0, 0.42, 0.46, 0.50);
	cairo_set_source(cr, cap);
	cairo_arc(cr, 0.0, 0.0, 6.6, 0.0, 2.0 * G_PI);
	cairo_fill(cr);
	cairo_pattern_destroy(cap);
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.42);
	cairo_set_line_width(cr, 0.8);
	cairo_arc(cr, 0.0, 0.0, 6.6, 0.0, 2.0 * G_PI);
	cairo_stroke(cr);

	cairo_restore(cr);
}

static void vinyl_draw_ctrl_btn(cairo_t *cr, double cx, double cy, int id,
		bool is_playing, int hover, int pressed, bool is_light) {
	bool is_hover = (hover == id);
	bool is_press = (pressed == id);

	if (is_hover || is_press) {
		if (is_light) {
			cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, is_press ? 0.14 : 0.08);
		} else {
			cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, is_press ? 0.22 : 0.12);
		}
		cairo_arc(cr, cx, cy, 20.0, 0.0, 2.0 * G_PI);
		cairo_fill(cr);
	}

	cairo_save(cr);
	cairo_translate(cr, cx, cy);
	if (is_press) cairo_scale(cr, 0.90, 0.90);

	/* Pass 0: soft drop shadow; Pass 1: theme-adaptive 3D fill */
	for (int pass = 0; pass < 2; pass++) {
		cairo_save(cr);
		if (pass == 0) {
			cairo_translate(cr, 0.0, 1.8);
			cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, is_light ? 0.10 : 0.34);
		} else {
			cairo_pattern_t *gp = cairo_pattern_create_linear(0.0, -11.0, 0.0, 11.0);
			if (is_light) {
				cairo_pattern_add_color_stop_rgba(gp, 0.0, 0.24, 0.27, 0.33, is_hover ? 1.0 : 0.96);
				cairo_pattern_add_color_stop_rgba(gp, 0.55, 0.13, 0.15, 0.20, is_hover ? 1.0 : 0.96);
				cairo_pattern_add_color_stop_rgba(gp, 1.0, 0.08, 0.10, 0.14, is_hover ? 1.0 : 0.96);
			} else {
				cairo_pattern_add_color_stop_rgba(gp, 0.0, 1.0, 1.0, 1.0, is_hover ? 1.0 : 0.98);
				cairo_pattern_add_color_stop_rgba(gp, 0.55, 0.90, 0.93, 0.96, is_hover ? 1.0 : 0.96);
				cairo_pattern_add_color_stop_rgba(gp, 1.0, 0.72, 0.77, 0.82, is_hover ? 0.98 : 0.94);
			}
			cairo_set_source(cr, gp);
			cairo_pattern_destroy(gp);
		}

		if (id == 1) {
			cairo_rrect(cr, -10.5, -9.5, 3.6, 19.0, 1.6);
			cairo_fill(cr);
			cairo_move_to(cr, -5.5, 0.0);
			cairo_line_to(cr, 8.8, -9.2);
			cairo_line_to(cr, 8.8, 9.2);
			cairo_close_path(cr);
			cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
			cairo_set_line_width(cr, 2.0);
			cairo_fill_preserve(cr);
			cairo_stroke(cr);
		} else if (id == 3) {
			cairo_move_to(cr, 5.5, 0.0);
			cairo_line_to(cr, -8.8, -9.2);
			cairo_line_to(cr, -8.8, 9.2);
			cairo_close_path(cr);
			cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
			cairo_set_line_width(cr, 2.0);
			cairo_fill_preserve(cr);
			cairo_stroke(cr);
			cairo_rrect(cr, 6.9, -9.5, 3.6, 19.0, 1.6);
			cairo_fill(cr);
		} else if (id == 2) {
			if (is_playing) {
				cairo_rrect(cr, -8.2, -10.2, 5.8, 20.4, 2.0);
				cairo_fill(cr);
				cairo_rrect(cr, 2.4, -10.2, 5.8, 20.4, 2.0);
				cairo_fill(cr);
			} else {
				cairo_move_to(cr, -6.5, -10.2);
				cairo_line_to(cr, 9.8, 0.0);
				cairo_line_to(cr, -6.5, 10.2);
				cairo_close_path(cr);
				cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
				cairo_set_line_width(cr, 2.2);
				cairo_fill_preserve(cr);
				cairo_stroke(cr);
			}
		}
		cairo_restore(cr);
	}
	cairo_restore(cr);
}

static void vinyl_draw_text_ellipsized(cairo_t *cr, const char *text, const char *font_desc_str,
		double x, double y, double max_width, double r, double g, double b, double a) {
	PangoLayout *layout = pango_cairo_create_layout(cr);
	PangoFontDescription *desc = pango_font_description_from_string(font_desc_str);
	pango_layout_set_font_description(layout, desc);
	pango_layout_set_text(layout, text ? text : "", -1);
	pango_layout_set_width(layout, (int)(max_width * PANGO_SCALE));
	pango_layout_set_height(layout, -1);
	pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);

	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_move_to(cr, x, y);
	pango_cairo_show_layout(cr, layout);

	pango_font_description_free(desc);
	g_object_unref(layout);
}

static int vinyl_hit_test(struct bar_app *app, double mx, double my) {
	double r2 = app->vinyl_btn_r * app->vinyl_btn_r;
	for (int i = 0; i < 3; i++) {
		double dx = mx - app->vinyl_btn_x[i];
		double dy = my - app->vinyl_btn_y;
		if (dx * dx + dy * dy <= r2) return i + 1;
	}
	return 0;
}

static void on_vinyl_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	int h = vinyl_hit_test(app, x, y);
	if (h != app->vinyl_hover) {
		app->vinyl_hover = h;
		if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
	}
}

static void on_vinyl_leave(GtkEventControllerMotion *ctrl, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	if (app->vinyl_hover != 0 || app->vinyl_pressed != 0) {
		app->vinyl_hover = 0;
		app->vinyl_pressed = 0;
		if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
	}
}

static void on_vinyl_pressed(GtkGestureClick *g, int n_press, double x, double y, gpointer data) {
	(void)g; (void)n_press;
	struct bar_app *app = data;
	app->vinyl_pressed = vinyl_hit_test(app, x, y);
	if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
}

static void on_vinyl_released(GtkGestureClick *g, int n_press, double x, double y, gpointer data) {
	(void)g; (void)n_press;
	struct bar_app *app = data;
	int hit = vinyl_hit_test(app, x, y);
	if (hit != 0 && hit == app->vinyl_pressed) {
		if (hit == 1) on_media_prev_clicked(NULL, app);
		else if (hit == 2) on_media_playpause_clicked(NULL, app);
		else if (hit == 3) on_media_next_clicked(NULL, app);
	}
	app->vinyl_pressed = 0;
	if (app->media_eq_area) gtk_widget_queue_draw(app->media_eq_area);
}

static void on_media_vinyl_full_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	double pad = 2.0;
	double cw = (double)width - pad * 2.0;
	double ch = (double)height - pad * 2.0;

	/* 1. Clip to solid card bounds (background drawn by tiny_morph_bin using m3.surface) */
	cairo_save(cr);
	cairo_rrect(cr, pad, pad, cw, ch, 28.0);
	cairo_clip(cr);

	/* 2. Large spinning LP & S-curved metallic tonearm */
	double vinyl_r  = fmin(ch * 0.42, 68.0);
	double vinyl_cx = pad + vinyl_r + 18.0;
	double vinyl_cy = pad + ch * 0.50;
	vinyl_draw_disc(cr, app, vinyl_cx, vinyl_cy, vinyl_r);
	vinyl_draw_tonearm(cr, vinyl_cx + vinyl_r * 0.92, pad + 34.0,
		clamp_d(app->tonearm_t, 0.0, 1.0));

	/* 3. Right column: bold crisp title, muted subtitle & sculpted glossy controls */
	double text_x = vinyl_cx + vinyl_r + 30.0;
	double text_max_w = cw - (text_x - pad) - 18.0;
	const char *title_s = app->media_track_str[0]
		? app->media_track_str : TR("暂无播放", "Nothing playing");
	const char *artist_s = app->media_artist_str[0]
		? app->media_artist_str : (app->media_playing ? TR("正在播放", "Playing") : TR("已暂停", "Paused"));

	bool is_light = app->is_light_theme;
	if (is_light) {
		vinyl_draw_text_ellipsized(cr, title_s, "Sans Bold 15.0",
			text_x, pad + ch * 0.27, text_max_w,
			app->m3.on_surface[0], app->m3.on_surface[1], app->m3.on_surface[2], 0.96);
		vinyl_draw_text_ellipsized(cr, artist_s, "Sans 10.5",
			text_x, pad + ch * 0.44, text_max_w,
			app->m3.on_surface_variant[0], app->m3.on_surface_variant[1], app->m3.on_surface_variant[2], 0.84);
	} else {
		vinyl_draw_text_ellipsized(cr, title_s, "Sans Bold 15.0",
			text_x, pad + ch * 0.27, text_max_w, 0.98, 0.99, 1.0, 1.0);
		vinyl_draw_text_ellipsized(cr, artist_s, "Sans 10.5",
			text_x, pad + ch * 0.44, text_max_w, 0.84, 0.89, 0.93, 0.72);
	}

	double ctrl_y = pad + ch * 0.71;
	app->vinyl_btn_r = 20.0;
	double btn_mid = text_x + text_max_w * 0.48;
	app->vinyl_btn_x[0] = btn_mid - 48.0;
	app->vinyl_btn_x[1] = btn_mid;
	app->vinyl_btn_x[2] = btn_mid + 48.0;
	app->vinyl_btn_y = ctrl_y;

	vinyl_draw_ctrl_btn(cr, app->vinyl_btn_x[0], ctrl_y, 1,
		app->media_playing, app->vinyl_hover, app->vinyl_pressed, is_light);
	vinyl_draw_ctrl_btn(cr, app->vinyl_btn_x[1], ctrl_y, 2,
		app->media_playing, app->vinyl_hover, app->vinyl_pressed, is_light);
	vinyl_draw_ctrl_btn(cr, app->vinyl_btn_x[2], ctrl_y, 3,
		app->media_playing, app->vinyl_hover, app->vinyl_pressed, is_light);

	cairo_restore(cr);
}

static GtkWidget *build_media_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_vexpand(page, TRUE);

	app->media_eq_area = gtk_drawing_area_new();
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->media_eq_area), 368);
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->media_eq_area), 168);
	gtk_widget_set_hexpand(app->media_eq_area, TRUE);
	gtk_widget_set_vexpand(app->media_eq_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->media_eq_area),
		on_media_vinyl_full_draw, app, NULL);

	GtkEventController *motion = gtk_event_controller_motion_new();
	g_signal_connect(motion, "motion", G_CALLBACK(on_vinyl_motion), app);
	g_signal_connect(motion, "leave", G_CALLBACK(on_vinyl_leave), app);
	gtk_widget_add_controller(app->media_eq_area, motion);

	GtkGesture *click = gtk_gesture_click_new();
	g_signal_connect(click, "pressed", G_CALLBACK(on_vinyl_pressed), app);
	g_signal_connect(click, "released", G_CALLBACK(on_vinyl_released), app);
	gtk_widget_add_controller(app->media_eq_area, GTK_EVENT_CONTROLLER(click));

	app->media_title_lbl = NULL;
	app->media_sub_lbl = NULL;
	app->media_play_img = NULL;
	app->media_disc_isl = NULL;
	app->media_cover_isl = NULL;

	gtk_box_append(GTK_BOX(page), app->media_eq_area);
	return page;
}

static gboolean __attribute__((unused)) on_block_scroll(GtkEventControllerScroll *ctrl,
		double dx, double dy, gpointer data) {
	(void)ctrl; (void)dx; (void)dy; (void)data;
	return TRUE;
}

static void __attribute__((unused)) disable_scroll_controllers(GtkWidget *w) {
	GListModel *ctrls = gtk_widget_observe_controllers(w);
	if (ctrls) {
		guint n = g_list_model_get_n_items(ctrls);
		for (guint i = 0; i < n; i++) {
			gpointer item = g_list_model_get_item(ctrls, i);
			if (GTK_IS_EVENT_CONTROLLER_SCROLL(item)) {
				gtk_event_controller_set_propagation_phase(
					GTK_EVENT_CONTROLLER(item), GTK_PHASE_NONE);
			}
			g_object_unref(item);
		}
		g_object_unref(ctrls);
	}
	for (GtkWidget *c = gtk_widget_get_first_child(w); c;
			c = gtk_widget_get_next_sibling(c)) {
		disable_scroll_controllers(c);
	}
}

static int cal_days_in_month(int year, int month0) {
	static const int dm[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
	if (month0 == 1) {
		bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
		return leap ? 29 : 28;
	}
	return dm[(month0 >= 0 && month0 < 12) ? month0 : 0];
}

static int cal_first_weekday_mon(int year, int month0) {
	struct tm t = {0};
	t.tm_year = year - 1900;
	t.tm_mon = month0;
	t.tm_mday = 1;
	t.tm_isdst = -1;
	mktime(&t);
	/* 0 = Mon .. 6 = Sun */
	return (t.tm_wday + 6) % 7;
}

static void on_cal_prev_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (app->cal_year == 0) {
		time_t now = time(NULL);
		struct tm t;
		localtime_r(&now, &t);
		app->cal_year = t.tm_year + 1900;
		app->cal_month = t.tm_mon;
	}
	app->cal_month--;
	if (app->cal_month < 0) {
		app->cal_month = 11;
		app->cal_year--;
	}
	if (app->clock_tank_area) gtk_widget_queue_draw(app->clock_tank_area);
}

static void on_cal_next_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (app->cal_year == 0) {
		time_t now = time(NULL);
		struct tm t;
		localtime_r(&now, &t);
		app->cal_year = t.tm_year + 1900;
		app->cal_month = t.tm_mon;
	}
	app->cal_month++;
	if (app->cal_month > 11) {
		app->cal_month = 0;
		app->cal_year++;
	}
	if (app->clock_tank_area) gtk_widget_queue_draw(app->clock_tank_area);
}

static void cairo_rrect(cairo_t *cr, double x, double y, double w, double h, double r) {
	if (r > h * 0.5) r = h * 0.5;
	if (r > w * 0.5) r = w * 0.5;
	cairo_new_sub_path(cr);
	cairo_arc(cr, x + w - r, y + r, r, -G_PI * 0.5, 0.0);
	cairo_arc(cr, x + w - r, y + h - r, r, 0.0, G_PI * 0.5);
	cairo_arc(cr, x + r, y + h - r, r, G_PI * 0.5, G_PI);
	cairo_arc(cr, x + r, y + r, r, G_PI, G_PI * 1.5);
	cairo_close_path(cr);
}

static void on_clock_dashboard_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height,
		gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	if (app && app->bar_style == 2) {
		on_style2_clock_draw(cr, width, height, app);
		return;
	}
	const struct m3_palette *m = &app->m3;
	time_t now = time(NULL);
	struct tm tm_now;
	localtime_r(&now, &tm_now);

	int cur_y = tm_now.tm_year + 1900;
	int cur_m = tm_now.tm_mon;
	int cur_d = tm_now.tm_mday;
	int disp_y = (app->cal_year > 0) ? app->cal_year : cur_y;
	int disp_m = (app->cal_year > 0) ? app->cal_month : cur_m;

	static const char *zh_months[12] = {
		"一月","二月","三月","四月","五月","六月",
		"七月","八月","九月","十月","十一月","十二月"
	};
	static const char *en_months[12] = {
		"Jan","Feb","Mar","Apr","May","Jun",
		"Jul","Aug","Sep","Oct","Nov","Dec"
	};
	static const char *zh_wd[7] = {"一","二","三","四","五","六","日"};
	static const char *en_wd[7] = {"Mo","Tu","We","Th","Fr","Sa","Su"};
	static const char *zh_wday_full[7] = {"周日","周一","周二","周三","周四","周五","周六"};
	static const char *en_wday_full[7] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};

	double left_w = (double)width * 0.50;
	double pad_x = 10.0;
	double right_x = left_w + 18.0;
	double right_w = (double)width - right_x - 8.0;

	/* Left: Month & Year header */
	char mh_txt[64];
	snprintf(mh_txt, sizeof(mh_txt), "%s", TR(zh_months[disp_m], en_months[disp_m]));
	char yr_txt[16];
	snprintf(yr_txt, sizeof(yr_txt), " %d", disp_y);

	PangoLayout *pl = pango_cairo_create_layout(cr);
	PangoFontDescription *fd = pango_font_description_from_string("Sans Bold 13");
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, mh_txt, -1);
	int mw = 0, mh = 0;
	pango_layout_get_pixel_size(pl, &mw, &mh);
	cairo_set_source_rgba(cr, m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.96);
	cairo_move_to(cr, pad_x, 8.0);
	pango_cairo_show_layout(cr, pl);

	pango_font_description_free(fd);
	fd = pango_font_description_from_string("Sans 12");
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, yr_txt, -1);
	cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.80);
	cairo_move_to(cr, pad_x + (double)mw + 2.0, 9.0);
	pango_cairo_show_layout(cr, pl);

	/* Weekday row */
	double cell_w = (left_w - pad_x) / 7.0;
	double wd_y = 40.0;
	pango_font_description_free(fd);
	fd = pango_font_description_from_string("Sans 9.5");
	pango_layout_set_font_description(pl, fd);
	for (int i = 0; i < 7; i++) {
		pango_layout_set_text(pl, TR(zh_wd[i], en_wd[i]), -1);
		int tw = 0, th = 0;
		pango_layout_get_pixel_size(pl, &tw, &th);
		cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.65);
		cairo_move_to(cr, pad_x + cell_w * i + (cell_w - tw) * 0.5, wd_y);
		pango_cairo_show_layout(cr, pl);
	}

	/* Date grid */
	int first_wd = cal_first_weekday_mon(disp_y, disp_m);
	int days = cal_days_in_month(disp_y, disp_m);
	double row_h = ((double)height - 66.0) / 6.0;
	if (row_h > 34.0) row_h = 34.0;
	double grid_y = 64.0;

	for (int d = 1; d <= days; d++) {
		int idx = first_wd + (d - 1);
		int col = idx % 7;
		int row = idx / 7;
		double cx = pad_x + cell_w * col + cell_w * 0.5;
		double cy = grid_y + row_h * row + row_h * 0.5;
		bool is_today = (disp_y == cur_y && disp_m == cur_m && d == cur_d);
		bool is_past = (disp_y < cur_y) || (disp_y == cur_y && disp_m < cur_m) ||
			(disp_y == cur_y && disp_m == cur_m && d < cur_d);
		bool is_wknd = (col >= 5);

		if (is_today) {
			cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 1.0);
			cairo_arc(cr, cx, cy, 11.5, 0.0, G_PI * 2.0);
			cairo_fill(cr);
		}

		char dbuf[8];
		snprintf(dbuf, sizeof(dbuf), "%d", d);
		pango_font_description_free(fd);
		fd = pango_font_description_from_string(is_today ? "Sans Bold 10" : "Sans 10");
		pango_layout_set_font_description(pl, fd);
		pango_layout_set_text(pl, dbuf, -1);
		int tw = 0, th = 0;
		pango_layout_get_pixel_size(pl, &tw, &th);
		if (is_today) {
			cairo_set_source_rgba(cr, m->on_primary[0], m->on_primary[1], m->on_primary[2], 1.0);
		} else if (is_past) {
			cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.50);
		} else if (is_wknd) {
			cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.78);
		} else {
			cairo_set_source_rgba(cr, m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.95);
		}
		cairo_move_to(cr, cx - tw * 0.5, cy - th * 0.5);
		pango_cairo_show_layout(cr, pl);
	}

	/* Right: Date + Weekday (Material You primary) */
	char dstr[32];
	if (is_zh_locale()) {
		snprintf(dstr, sizeof(dstr), "%d月%d日", cur_m + 1, cur_d);
	} else {
		snprintf(dstr, sizeof(dstr), "%s %d", en_months[cur_m], cur_d);
	}
	const char *wstr = TR(zh_wday_full[tm_now.tm_wday], en_wday_full[tm_now.tm_wday]);

	double top_y = 26.0;
	pango_font_description_free(fd);
	fd = pango_font_description_from_string("Sans Bold 13");
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, dstr, -1);
	int dw = 0, dh = 0;
	pango_layout_get_pixel_size(pl, &dw, &dh);
	pango_layout_set_text(pl, wstr, -1);
	int ww = 0, wh = 0;
	pango_layout_get_pixel_size(pl, &ww, &wh);
	double total_dw = (double)dw + 8.0 + (double)ww;
	double dx = right_x + (right_w - total_dw) * 0.5;

	pango_layout_set_text(pl, dstr, -1);
	cairo_set_source_rgba(cr, m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.96);
	cairo_move_to(cr, dx, top_y);
	pango_cairo_show_layout(cr, pl);

	pango_layout_set_text(pl, wstr, -1);
	cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 1.0);
	cairo_move_to(cr, dx + (double)dw + 8.0, top_y);
	pango_cairo_show_layout(cr, pl);

	/* Right: Huge dual-tone clock HH (primary) :MM (on_surface) */
	char hh_s[8], mm_s[8];
	snprintf(hh_s, sizeof(hh_s), "%02d", tm_now.tm_hour);
	snprintf(mm_s, sizeof(mm_s), ":%02d", tm_now.tm_min);
	pango_font_description_free(fd);
	fd = pango_font_description_from_string("Sans Bold 46");
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, hh_s, -1);
	int hhw = 0, hhh = 0;
	pango_layout_get_pixel_size(pl, &hhw, &hhh);
	pango_layout_set_text(pl, mm_s, -1);
	int mmw = 0, mmh = 0;
	pango_layout_get_pixel_size(pl, &mmw, &mmh);
	double clk_x = right_x + (right_w - (double)(hhw + mmw)) * 0.5;
	double clk_y = 60.0;

	pango_layout_set_text(pl, hh_s, -1);
	cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 1.0);
	cairo_move_to(cr, clk_x, clk_y);
	pango_cairo_show_layout(cr, pl);

	pango_layout_set_text(pl, mm_s, -1);
	cairo_set_source_rgba(cr, m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.98);
	cairo_move_to(cr, clk_x + (double)hhw, clk_y);
	pango_cairo_show_layout(cr, pl);

	/* Right: Two progress bars (Today & This Week) */
	double secs_today = (double)(tm_now.tm_hour * 3600 + tm_now.tm_min * 60 + tm_now.tm_sec);
	double day_pct = secs_today / 86400.0;
	int wday_mon = (tm_now.tm_wday + 6) % 7; /* 0..6 */
	double week_pct = ((double)wday_mon + day_pct) / 7.0;

	double bar_gap = 16.0;
	double bw = (right_w - bar_gap) * 0.5;
	double bar_y = 162.0;
	double lbl_y = 140.0;
	double sub_y = 176.0;

	char day_lbl[32], wk_lbl[32], sec_lbl[16], wnum_lbl[32];
	snprintf(day_lbl, sizeof(day_lbl), "%s %.0f%%", TR("今日", "Today"), day_pct * 100.0);
	snprintf(wk_lbl, sizeof(wk_lbl), "%s %.0f%%", TR("本周", "Week"), week_pct * 100.0);
	snprintf(sec_lbl, sizeof(sec_lbl), "%02d:%02d:%02d", tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec);
	if (is_zh_locale()) {
		snprintf(wnum_lbl, sizeof(wnum_lbl), "周%d/7", wday_mon + 1);
	} else {
		snprintf(wnum_lbl, sizeof(wnum_lbl), "Day %d/7", wday_mon + 1);
	}

	pango_font_description_free(fd);
	fd = pango_font_description_from_string("Sans 9.5");
	pango_layout_set_font_description(pl, fd);

	/* Today bar */
	pango_layout_set_text(pl, day_lbl, -1);
	cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 0.96);
	cairo_move_to(cr, right_x, lbl_y);
	pango_cairo_show_layout(cr, pl);

	cairo_rrect(cr, right_x, bar_y, bw, 4.5, 2.25);
	cairo_set_source_rgba(cr, m->surface_container_highest[0], m->surface_container_highest[1], m->surface_container_highest[2], 0.85);
	cairo_fill(cr);
	double dfill = bw * day_pct;
	if (dfill < 4.5) dfill = 4.5;
	cairo_rrect(cr, right_x, bar_y, dfill, 4.5, 2.25);
	cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 1.0);
	cairo_fill(cr);

	pango_layout_set_text(pl, sec_lbl, -1);
	cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.78);
	cairo_move_to(cr, right_x, sub_y);
	pango_cairo_show_layout(cr, pl);

	/* Week bar */
	double bx2 = right_x + bw + bar_gap;
	pango_layout_set_text(pl, wk_lbl, -1);
	cairo_set_source_rgba(cr, m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.88);
	cairo_move_to(cr, bx2, lbl_y);
	pango_cairo_show_layout(cr, pl);

	cairo_rrect(cr, bx2, bar_y, bw, 4.5, 2.25);
	cairo_set_source_rgba(cr, m->surface_container_highest[0], m->surface_container_highest[1], m->surface_container_highest[2], 0.85);
	cairo_fill(cr);
	double wfill = bw * week_pct;
	if (wfill < 4.5) wfill = 4.5;
	cairo_rrect(cr, bx2, bar_y, wfill, 4.5, 2.25);
	cairo_set_source_rgba(cr, m->tertiary[0], m->tertiary[1], m->tertiary[2], 0.90);
	cairo_fill(cr);

	pango_layout_set_text(pl, wnum_lbl, -1);
	cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.78);
	cairo_move_to(cr, bx2, sub_y);
	pango_cairo_show_layout(cr, pl);

	pango_font_description_free(fd);
	g_object_unref(pl);
}

static GtkWidget *build_clock_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_vexpand(page, TRUE);

	GtkWidget *ov = gtk_overlay_new();
	gtk_widget_set_hexpand(ov, TRUE);
	gtk_widget_set_vexpand(ov, TRUE);

	app->clock_tank_area = gtk_drawing_area_new();
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->clock_tank_area), 460);
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->clock_tank_area), 216);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->clock_tank_area),
		on_clock_dashboard_draw, app, NULL);
	gtk_overlay_set_child(GTK_OVERLAY(ov), app->clock_tank_area);

	/* Mouse drag + scroll wheel rotation for the 8 hourly weather pills */
	GtkGesture *orbit_drag = gtk_gesture_drag_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(orbit_drag), GDK_BUTTON_PRIMARY);
	g_signal_connect(orbit_drag, "drag-begin", G_CALLBACK(on_clock_orbit_drag_begin), app);
	g_signal_connect(orbit_drag, "drag-update", G_CALLBACK(on_clock_orbit_drag_update), app);
	g_signal_connect(orbit_drag, "drag-end", G_CALLBACK(on_clock_orbit_drag_end), app);
	gtk_widget_add_controller(app->clock_tank_area, GTK_EVENT_CONTROLLER(orbit_drag));

	GtkEventController *orbit_scroll = gtk_event_controller_scroll_new(
		GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
	g_signal_connect(orbit_scroll, "scroll", G_CALLBACK(on_clock_orbit_scroll), app);
	gtk_widget_add_controller(app->clock_tank_area, orbit_scroll);

	/* Prev / Next month buttons positioned neatly inside the top-right of the 216px calendar card */
	GtkWidget *nav = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_set_halign(nav, GTK_ALIGN_START);
	gtk_widget_set_valign(nav, GTK_ALIGN_START);
	gtk_widget_set_margin_start(nav, 150);
	gtk_widget_set_margin_top(nav, 10);

	GtkWidget *prev_btn = gtk_button_new_with_label("‹");
	gtk_widget_add_css_class(prev_btn, "di-icon-btn");
	gtk_widget_add_css_class(prev_btn, "cal-nav-btn");
	g_signal_connect(prev_btn, "clicked", G_CALLBACK(on_cal_prev_clicked), app);

	GtkWidget *next_btn = gtk_button_new_with_label("›");
	gtk_widget_add_css_class(next_btn, "di-icon-btn");
	gtk_widget_add_css_class(next_btn, "cal-nav-btn");
	g_signal_connect(next_btn, "clicked", G_CALLBACK(on_cal_next_clicked), app);

	gtk_box_append(GTK_BOX(nav), prev_btn);
	gtk_box_append(GTK_BOX(nav), next_btn);
	gtk_overlay_add_overlay(GTK_OVERLAY(ov), nav);

	gtk_box_append(GTK_BOX(page), ov);
	return page;
}

static const char *SVG_LOCK =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='5' y='11' width='14' height='10' rx='2'/>"
	"<path d='M8 11V7a4 4 0 0 1 8 0v4'/></svg>";

static void on_power_action_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	int act = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "pwr-act"));
	hide_island(app);
	if (act == 1) {
		ipc_send(app, "LOCK_SCREEN\n");
	} else if (act == 2) {
		ipc_send(app, "QUIT\n");
	} else if (act == 3) {
		ipc_send(app, "LOCK_SCREEN\n");
		const char *const argv[] = {"systemctl", "suspend", NULL};
		run_fire_and_forget(argv);
	} else if (act == 4) {
		const char *const argv[] = {"systemctl", "reboot", NULL};
		run_fire_and_forget(argv);
	} else if (act == 5) {
		const char *const argv[] = {"systemctl", "poweroff", NULL};
		run_fire_and_forget(argv);
	}
}

static GtkWidget *build_power_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_set_hexpand(page, TRUE);
	gtk_box_set_homogeneous(GTK_BOX(page), TRUE);

	const char *icons[5] = {"🔒", "↪", "⏸", "↻", "⏻"};
	const char *labels[5] = {
		TR("锁定", "Lock"),
		TR("注销", "Logout"),
		TR("锁定并挂起", "Suspend"),
		TR("重启", "Reboot"),
		TR("关机", "Poweroff")
	};
	for (int i = 0; i < 5; i++) {
		GtkWidget *btn = gtk_button_new();
		gtk_widget_add_css_class(btn, (i == 4) ? "pwr-danger" : "pwr-card");
		gtk_widget_set_focus_on_click(btn, FALSE);
		g_object_set_data(G_OBJECT(btn), "pwr-act", GINT_TO_POINTER(i + 1));
		g_signal_connect(btn, "clicked", G_CALLBACK(on_power_action_clicked), app);

		GtkWidget *ov = gtk_overlay_new();
		GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
		gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);
		gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);
		GtkWidget *ilbl = (i == 0)
			? make_vector_icon(app, NULL, SVG_LOCK, 20, ICON_ON_SURFACE)
			: gtk_label_new(icons[i]);
		if (i != 0) gtk_widget_add_css_class(ilbl, "pwr-ico");
		GtkWidget *tlbl = gtk_label_new(labels[i]);
		gtk_widget_add_css_class(tlbl, "pwr-lbl");
		gtk_box_append(GTK_BOX(vbox), ilbl);
		gtk_box_append(GTK_BOX(vbox), tlbl);
		gtk_overlay_set_child(GTK_OVERLAY(ov), vbox);

		char nbuf[4];
		snprintf(nbuf, sizeof(nbuf), "%d", i + 1);
		GtkWidget *badge = gtk_label_new(nbuf);
		gtk_widget_add_css_class(badge, "pwr-badge");
		gtk_widget_set_halign(badge, GTK_ALIGN_END);
		gtk_widget_set_valign(badge, GTK_ALIGN_START);
		gtk_overlay_add_overlay(GTK_OVERLAY(ov), badge);

		gtk_button_set_child(GTK_BUTTON(btn), ov);
		gtk_box_append(GTK_BOX(page), btn);
	}
	return page;
}

static void __attribute__((unused)) on_home_apps_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	show_island(user_data, ISLAND_LAUNCHER, NULL);
}

static void save_bar_settings(const struct bar_app *app) {
	if (!app) return;
	const char *cfg_dir = g_get_user_config_dir();
	if (!cfg_dir) return;
	char dir_path[512];
	snprintf(dir_path, sizeof(dir_path), "%s/kasumi", cfg_dir);
	g_mkdir_with_parents(dir_path, 0755);
	char path[560];
	snprintf(path, sizeof(path), "%s/bar_settings.conf", dir_path);
	FILE *fp = fopen(path, "w");
	if (!fp) return;
	fprintf(fp, "bar_glass=%d\n", app->bar_glass ? 1 : 0);
	fprintf(fp, "bar_glass_radius=%d\n", app->bar_glass_radius);
	fprintf(fp, "bar_glass_alpha=%.2f\n", app->bar_glass_alpha);
	fprintf(fp, "bar_glass_blur=%.2f\n", app->bar_glass_blur);
	fprintf(fp, "is_light_theme=%d\n", app->is_light_theme ? 1 : 0);
	fprintf(fp, "dock_enabled=%d\n", app->dock_enabled ? 1 : 0);
	fprintf(fp, "dock_style=%d\n", app->dock_style);
	fprintf(fp, "dock_glass_radius=%d\n", app->dock_glass_radius);
	fprintf(fp, "dock_glass_alpha=%.2f\n", app->dock_glass_alpha);
	fprintf(fp, "dock_glass_blur=%.2f\n", app->dock_glass_blur);
	fprintf(fp, "bar_style=%d\n", app->bar_style);
	fprintf(fp, "widgets_snap=%d\n", app->widgets_snap ? 1 : 0);
	fprintf(fp, "widgets_grid=%d\n", app->widgets_grid);
	fclose(fp);
}

static void load_bar_settings(struct bar_app *app) {
	if (!app) return;
	app->bar_glass = false;
	app->bar_glass_radius = 12;
	app->bar_glass_alpha = 0.56;
	app->bar_glass_blur = 1.00;
	app->dock_style = 0;
	app->dock_glass_radius = 20;
	app->dock_glass_alpha = 0.26;
	app->dock_glass_blur = 0.92;
	app->bar_style = 0;
	app->widgets_snap = true;
	app->widgets_grid = 16;
	const char *cfg_dir = g_get_user_config_dir();
	if (!cfg_dir) return;
	char path[560];
	snprintf(path, sizeof(path), "%s/kasumi/bar_settings.conf", cfg_dir);
	FILE *fp = fopen(path, "r");
	if (!fp) return;
	char line[128];
	while (fgets(line, sizeof(line), fp)) {
		int iv = 0;
		double dv = 0.0;
		if (sscanf(line, "bar_glass=%d", &iv) == 1) {
			app->bar_glass = (iv != 0);
		} else if (sscanf(line, "bar_glass_radius=%d", &iv) == 1) {
			if (iv >= 0 && iv <= 24) app->bar_glass_radius = iv;
		} else if (sscanf(line, "bar_glass_alpha=%lf", &dv) == 1) {
			app->bar_glass_alpha = clamp_d(dv, 0.10, 0.92);
		} else if (sscanf(line, "bar_glass_blur=%lf", &dv) == 1) {
			app->bar_glass_blur = clamp_d(dv, 0.0, 1.0);
		} else if (sscanf(line, "is_light_theme=%d", &iv) == 1) {
			app->is_light_theme = (iv != 0);
		} else if (sscanf(line, "dock_enabled=%d", &iv) == 1) {
			app->dock_enabled = (iv != 0);
		} else if (sscanf(line, "dock_style=%d", &iv) == 1) {
			if (iv >= 0 && iv <= 1) app->dock_style = iv;
		} else if (sscanf(line, "dock_glass_radius=%d", &iv) == 1) {
			if (iv >= 0 && iv <= 29) app->dock_glass_radius = iv;
		} else if (sscanf(line, "dock_glass_alpha=%lf", &dv) == 1) {
			app->dock_glass_alpha = clamp_d(dv, 0.06, 0.88);
		} else if (sscanf(line, "dock_glass_blur=%lf", &dv) == 1) {
			app->dock_glass_blur = clamp_d(dv, 0.0, 1.0);
		} else if (sscanf(line, "bar_style=%d", &iv) == 1) {
			if (iv >= 0 && iv <= 2) app->bar_style = iv;
		} else if (sscanf(line, "widgets_snap=%d", &iv) == 1) {
			app->widgets_snap = (iv != 0);
		} else if (sscanf(line, "widgets_grid=%d", &iv) == 1) {
			if (iv == 8 || iv == 16 || iv == 24 || iv == 32) app->widgets_grid = iv;
		}
	}
	fclose(fp);
}

static void __attribute__((unused)) on_home_theme_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	app->is_light_theme = !app->is_light_theme;
	start_theme_transition(app, false);
	save_bar_settings(app);
}

static void __attribute__((unused)) on_home_lock_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	hide_island(app);
	ipc_send(app, "LOCK_SCREEN\n");
}

static void __attribute__((unused)) on_home_chart_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	const struct m3_palette *m = &app->m3;
	cairo_rounded_rect(cr, 0, 0, (double)w, (double)h, 14.0);
	cairo_set_source_rgb(cr, m->surface_container[0], m->surface_container[1], m->surface_container[2]);
	cairo_fill(cr);

	int n = app->hist_count;
	if (n < 2) return;
	const double pad = 12.0;
	double cw = (double)w - 2.0 * pad;
	double ch = (double)h - 2.0 * pad;

	cairo_new_sub_path(cr);
	for (int i = 0; i < n; i++) {
		double px = pad + ((double)i / 35.0) * cw;
		double py = pad + ch * (1.0 - clamp_d(app->ram_hist[i] / 100.0, 0.0, 1.0));
		if (i == 0) cairo_move_to(cr, px, py);
		else cairo_line_to(cr, px, py);
	}
	cairo_set_source_rgba(cr, m->tertiary[0], m->tertiary[1], m->tertiary[2], 0.85);
	cairo_set_line_width(cr, 2.0);
	cairo_stroke(cr);

	cairo_new_sub_path(cr);
	for (int i = 0; i < n; i++) {
		double px = pad + ((double)i / 35.0) * cw;
		double py = pad + ch * (1.0 - clamp_d(app->cpu_hist[i] / 100.0, 0.0, 1.0));
		if (i == 0) cairo_move_to(cr, px, py);
		else cairo_line_to(cr, px, py);
	}
	cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 0.95);
	cairo_set_line_width(cr, 2.4);
	cairo_stroke(cr);
}

static void sync_bar_glass_blur(struct bar_app *app) {
	if (!app) return;
	/* Bar frosted glass applies ONLY to the default bar style (bar_style == 0) */
	if (app->bar_glass && app->bar_style == 0) {
		int ow = (app->out_w > 20) ? app->out_w : 1280;
		int r = (app->bar_glass_radius >= 0 && app->bar_glass_radius <= 24)
			? app->bar_glass_radius : 12;
		double b = clamp_d(app->bar_glass_blur, 0.0, 1.0);
		int bx = 10, by = 4, bw = ow - 20, bh = 36;
		if (app->bar_root && app->bar_win) {
			graphene_rect_t bounds;
			if (gtk_widget_compute_bounds(app->bar_root, app->bar_win, &bounds) &&
					bounds.size.width > 20.0f && bounds.size.height > 8.0f) {
				bx = 10 + (int)floor((double)bounds.origin.x);
				by = (int)floor((double)bounds.origin.y);
				bw = (int)ceil((double)bounds.size.width);
				bh = (int)ceil((double)bounds.size.height);
			}
		}
		int max_r = (bh > 2) ? (bh / 2) : 14;
		int nr = (r > max_r) ? max_r : r;
		char cmd[96];
		snprintf(cmd, sizeof(cmd), "ISLAND_BLUR %d %d %d %d %d %.3f\n", bx, by, bw, bh, nr, b);
		ipc_send(app, cmd);
	} else {
		ipc_send(app, "ISLAND_BLUR 0\n");
	}
}

static gboolean on_bar_glass_toggled(GtkSwitch *sw, gboolean state, gpointer user_data) {
	(void)sw;
	struct bar_app *app = user_data;
	app->bar_glass = (state == TRUE);
	apply_m3_theme_css_pal(app, &app->m3);
	queue_theme_redraws(app);
	sync_bar_glass_blur(app);
	save_bar_settings(app);
	sync_bar_glass_controls_sensitive(app);
	return FALSE;
}

static void on_bar_glass_radius_changed(GtkRange *range, gpointer user_data) {
	struct bar_app *app = user_data;
	app->bar_glass_radius = (int)lround(gtk_range_get_value(range));
	if (app->bar_glass_r_lbl) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%dpx", app->bar_glass_radius);
		gtk_label_set_text(GTK_LABEL(app->bar_glass_r_lbl), buf);
	}
	apply_m3_theme_css_pal(app, &app->m3);
	if (app->bar_glass) sync_bar_glass_blur(app);
	save_bar_settings(app);
}

static void on_bar_glass_blur_changed(GtkRange *range, gpointer user_data) {
	struct bar_app *app = user_data;
	app->bar_glass_blur = gtk_range_get_value(range);
	if (app->bar_glass_b_lbl) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%.0f%%", app->bar_glass_blur * 100.0);
		gtk_label_set_text(GTK_LABEL(app->bar_glass_b_lbl), buf);
	}
	if (app->bar_glass) sync_bar_glass_blur(app);
	save_bar_settings(app);
}

static void on_settings_moon_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	GtkWidget *par = gtk_widget_get_parent(GTK_WIDGET(btn));
	if (par) {
		for (GtkWidget *c = gtk_widget_get_first_child(par); c;
				c = gtk_widget_get_next_sibling(c)) {
			if (c == GTK_WIDGET(btn)) gtk_widget_add_css_class(c, "di-chip-active");
			else gtk_widget_remove_css_class(c, "di-chip-active");
		}
	}
	if (app->is_light_theme) {
		app->is_light_theme = false;
		start_theme_transition(app, false);
		save_bar_settings(app);
	}
}

static void on_settings_sun_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	GtkWidget *par = gtk_widget_get_parent(GTK_WIDGET(btn));
	if (par) {
		for (GtkWidget *c = gtk_widget_get_first_child(par); c;
				c = gtk_widget_get_next_sibling(c)) {
			if (c == GTK_WIDGET(btn)) gtk_widget_add_css_class(c, "di-chip-active");
			else gtk_widget_remove_css_class(c, "di-chip-active");
		}
	}
	if (!app->is_light_theme) {
		app->is_light_theme = true;
		start_theme_transition(app, false);
		save_bar_settings(app);
	}
}

static void on_bar_glass_alpha_changed(GtkRange *range, gpointer user_data) {
	struct bar_app *app = user_data;
	app->bar_glass_alpha = gtk_range_get_value(range);
	if (app->bar_glass_a_lbl) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%.0f%%", app->bar_glass_alpha * 100.0);
		gtk_label_set_text(GTK_LABEL(app->bar_glass_a_lbl), buf);
	}
	apply_m3_theme_css_pal(app, &app->m3);
	save_bar_settings(app);
}

static void about_refresh_labels(struct bar_app *app, GtkWidget *about_card);

static void on_settings_nav_clicked(GtkButton *btn, gpointer user_data) {
	(void)user_data;
	GtkStack *stk = GTK_STACK(g_object_get_data(G_OBJECT(btn), "settings-stack"));
	const char *page_name = g_object_get_data(G_OBJECT(btn), "settings-page");
	GtkWidget *nav = GTK_WIDGET(g_object_get_data(G_OBJECT(btn), "settings-nav"));
	if (stk && page_name) {
		gtk_stack_set_visible_child_name(stk, page_name);
		if (strcmp(page_name, "about") == 0) {
			GtkWidget *ab_card = g_object_get_data(G_OBJECT(stk), "about-card");
			if (ab_card) about_refresh_labels(user_data, ab_card);
		}
	}
	if (nav) {
		for (GtkWidget *c = gtk_widget_get_first_child(nav); c;
				c = gtk_widget_get_next_sibling(c)) {
			if (GTK_IS_BUTTON(c)) {
				if (c == GTK_WIDGET(btn)) gtk_widget_add_css_class(c, "di-chip-active");
				else gtk_widget_remove_css_class(c, "di-chip-active");
			}
		}
	}
}

static void __attribute__((unused)) on_open_wallpaper_from_settings(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	toggle_island(app, ISLAND_WALLPAPER, GTK_WIDGET(btn));
}

static GtkWidget *make_setting_row(const char *title, const char *desc, GtkWidget *ctrl) {
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_set_margin_top(row, 4);
	gtk_widget_set_margin_bottom(row, 4);
	GtkWidget *lcol = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(lcol, TRUE);
	GtkWidget *tl = gtk_label_new(title);
	gtk_widget_set_halign(tl, GTK_ALIGN_START);
	gtk_widget_add_css_class(tl, "di-title");
	gtk_box_append(GTK_BOX(lcol), tl);
	if (desc && desc[0]) {
		GtkWidget *dl = gtk_label_new(desc);
		gtk_widget_set_halign(dl, GTK_ALIGN_START);
		gtk_widget_add_css_class(dl, "di-subtitle");
		gtk_box_append(GTK_BOX(lcol), dl);
	}
	gtk_widget_set_valign(ctrl, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(row), lcol);
	gtk_box_append(GTK_BOX(row), ctrl);
	return row;
}

static GtkWidget *build_windows_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_vexpand(page, TRUE);

	/* Tab switcher: Today App Usage (Style 2) | Live Windows */
	GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *title = gtk_label_new(TR("系统与窗口", "Activity & Windows"));
	gtk_widget_set_hexpand(title, TRUE);
	gtk_widget_set_halign(title, GTK_ALIGN_START);
	gtk_widget_add_css_class(title, "di-title");
	gtk_box_append(GTK_BOX(hdr), title);

	const char *tnames[2] = { TR("应用时长", "Usage"), TR("运行窗口", "Windows") };
	for (int i = 0; i < 2; i++) {
		GtkWidget *tb = gtk_button_new_with_label(tnames[i]);
		gtk_widget_add_css_class(tb, "di-chip");
		if (i == 0) gtk_widget_add_css_class(tb, "di-chip-active");
		g_object_set_data(G_OBJECT(tb), "win-tab", GINT_TO_POINTER(i));
		g_signal_connect(tb, "clicked", G_CALLBACK(on_win_tab_clicked), app);
		app->win_tab_btns[i] = tb;
		gtk_box_append(GTK_BOX(hdr), tb);
	}

	app->win_hub_stack = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(app->win_hub_stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(app->win_hub_stack), 95);
	gtk_widget_set_hexpand(app->win_hub_stack, TRUE);
	gtk_widget_set_vexpand(app->win_hub_stack, TRUE);

	/* Usage tab */
	GtkWidget *upage = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	GtkWidget *stats_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_box_set_homogeneous(GTK_BOX(stats_row), TRUE);
	GtkWidget *c_avg = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_add_css_class(c_avg, "usage-stat-card");
	GtkWidget *la = gtk_label_new(TR("日均使用", "Daily Average"));
	gtk_widget_add_css_class(la, "usage-lbl");
	app->usage_avg_lbl = gtk_label_new("0h 0m");
	gtk_widget_add_css_class(app->usage_avg_lbl, "usage-big");
	gtk_box_append(GTK_BOX(c_avg), la);
	gtk_box_append(GTK_BOX(c_avg), app->usage_avg_lbl);

	GtkWidget *c_tod = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_add_css_class(c_tod, "usage-stat-card");
	GtkWidget *lt = gtk_label_new(TR("今日总计", "Today Total"));
	gtk_widget_add_css_class(lt, "usage-lbl");
	app->usage_today_lbl = gtk_label_new("0h 0m");
	gtk_widget_add_css_class(app->usage_today_lbl, "usage-big");
	gtk_box_append(GTK_BOX(c_tod), lt);
	gtk_box_append(GTK_BOX(c_tod), app->usage_today_lbl);
	gtk_box_append(GTK_BOX(stats_row), c_avg);
	gtk_box_append(GTK_BOX(stats_row), c_tod);

	app->usage_chart_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(app->usage_chart_area, -1, 108);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->usage_chart_area), on_usage_chart_draw, app, NULL);

	app->usage_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *uscroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(uscroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(uscroll, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(uscroll), app->usage_list_box);

	gtk_box_append(GTK_BOX(upage), stats_row);
	gtk_box_append(GTK_BOX(upage), app->usage_chart_area);
	gtk_box_append(GTK_BOX(upage), uscroll);

	/* Live Windows tab */
	app->draw_apps_flow = gtk_flow_box_new();
	gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(app->draw_apps_flow), 5);
	gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(app->draw_apps_flow), GTK_SELECTION_NONE);
	gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(app->draw_apps_flow), 10);
	gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(app->draw_apps_flow), 10);
	gtk_widget_set_halign(app->draw_apps_flow, GTK_ALIGN_START);
	gtk_widget_set_valign(app->draw_apps_flow, GTK_ALIGN_START);

	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_hexpand(scroll, TRUE);
	gtk_widget_set_vexpand(scroll, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), app->draw_apps_flow);

	gtk_stack_add_named(GTK_STACK(app->win_hub_stack), upage, "usage");
	gtk_stack_add_named(GTK_STACK(app->win_hub_stack), scroll, "wins");

	gtk_box_append(GTK_BOX(page), hdr);
	gtk_box_append(GTK_BOX(page), app->win_hub_stack);
	return page;
}

/* ============================================================================
 * Google-style Bottom Dock & App Drawer (drag-to-pin, hover magnification)
 * ============================================================================ */

static void rebuild_dock_icons(struct bar_app *app);
static void update_dock_layout_and_input(struct bar_app *app);
static void set_dock_drawer_open(struct bar_app *app, bool open);
static void populate_dock_drawer(struct bar_app *app);

static void save_dock_pins(const struct bar_app *app) {
	if (!app || !app->dock_pins) return;
	const char *cfg_dir = g_get_user_config_dir();
	if (!cfg_dir) return;
	char dir_path[512];
	snprintf(dir_path, sizeof(dir_path), "%s/kasumi", cfg_dir);
	g_mkdir_with_parents(dir_path, 0755);
	char path[560];
	snprintf(path, sizeof(path), "%s/dock_pins.conf", dir_path);
	FILE *fp = fopen(path, "w");
	if (!fp) return;
	for (guint i = 0; i < app->dock_pins->len; i++) {
		const char *id = g_ptr_array_index(app->dock_pins, i);
		if (id && id[0]) fprintf(fp, "%s\n", id);
	}
	fclose(fp);
}

static bool dock_is_pinned(const struct bar_app *app, const char *id) {
	if (!app || !app->dock_pins || !id || !id[0]) return false;
	for (guint i = 0; i < app->dock_pins->len; i++) {
		const char *p = g_ptr_array_index(app->dock_pins, i);
		if (p && strcmp(p, id) == 0) return true;
	}
	return false;
}

static void dock_update_pin_cnt_label(struct bar_app *app) {
	if (!app || !app->dock_pin_cnt_lbl) return;
	char buf[32];
	guint n = app->dock_pins ? app->dock_pins->len : 0;
	snprintf(buf, sizeof(buf), "%u", n);
	gtk_label_set_text(GTK_LABEL(app->dock_pin_cnt_lbl), buf);
}

static void dock_seed_default_pins(struct bar_app *app) {
	if (!app->dock_pins) {
		app->dock_pins = g_ptr_array_new_with_free_func(g_free);
	}
	g_ptr_array_set_size(app->dock_pins, 0);
	g_ptr_array_add(app->dock_pins, g_strdup("__tiny_files__"));

	const char *terms[] = {"kitty.desktop", "alacritty.desktop", "foot.desktop", "org.gnome.Terminal.desktop", NULL};
	const char *browsers[] = {"firefox.desktop", "google-chrome.desktop", "chromium.desktop", "zen-browser.desktop", NULL};
	GList *all = g_app_info_get_all();
	for (int k = 0; terms[k]; k++) {
		bool found = false;
		for (GList *l = all; l; l = l->next) {
			const char *did = g_app_info_get_id(G_APP_INFO(l->data));
			if (did && g_ascii_strcasecmp(did, terms[k]) == 0) {
				g_ptr_array_add(app->dock_pins, g_strdup(did));
				found = true;
				break;
			}
		}
		if (found) break;
	}
	for (int k = 0; browsers[k]; k++) {
		bool found = false;
		for (GList *l = all; l; l = l->next) {
			const char *did = g_app_info_get_id(G_APP_INFO(l->data));
			if (did && g_ascii_strcasecmp(did, browsers[k]) == 0) {
				g_ptr_array_add(app->dock_pins, g_strdup(did));
				found = true;
				break;
			}
		}
		if (found) break;
	}
	g_list_free_full(all, g_object_unref);
}

static void load_dock_pins(struct bar_app *app) {
	if (!app->dock_pins) {
		app->dock_pins = g_ptr_array_new_with_free_func(g_free);
	} else {
		g_ptr_array_set_size(app->dock_pins, 0);
	}
	const char *cfg_dir = g_get_user_config_dir();
	if (!cfg_dir) {
		dock_seed_default_pins(app);
		return;
	}
	char path[560];
	snprintf(path, sizeof(path), "%s/kasumi/dock_pins.conf", cfg_dir);
	FILE *fp = fopen(path, "r");
	if (!fp) {
		dock_seed_default_pins(app);
		return;
	}
	char line[256];
	while (fgets(line, sizeof(line), fp)) {
		g_strstrip(line);
		if (line[0] && !dock_is_pinned(app, line)) {
			g_ptr_array_add(app->dock_pins, g_strdup(line));
		}
	}
	fclose(fp);
}

static void dock_insert_pin_at(struct bar_app *app, const char *id, int idx) {
	if (!app || !id || !id[0]) return;
	if (!app->dock_pins) app->dock_pins = g_ptr_array_new_with_free_func(g_free);

	int max_n = (int)app->dock_pins->len;
	if (idx < 0) idx = max_n;
	if (idx > max_n) idx = max_n;

	int existing = -1;
	for (guint i = 0; i < app->dock_pins->len; i++) {
		const char *p = g_ptr_array_index(app->dock_pins, i);
		if (p && strcmp(p, id) == 0) {
			existing = (int)i;
			break;
		}
	}

	if (existing >= 0) {
		if (existing == idx || existing + 1 == idx) return;
		char *copy = g_strdup(id);
		g_ptr_array_remove_index(app->dock_pins, (guint)existing);
		if (existing < idx) idx--;
		if (idx < 0) idx = 0;
		if (idx > (int)app->dock_pins->len) idx = (int)app->dock_pins->len;
		g_ptr_array_insert(app->dock_pins, (guint)idx, copy);
	} else {
		g_ptr_array_insert(app->dock_pins, (guint)idx, g_strdup(id));
	}
	save_dock_pins(app);
	dock_update_pin_cnt_label(app);
	rebuild_dock_icons(app);
	update_dock_layout_and_input(app);
}

static void __attribute__((unused)) dock_add_pin(struct bar_app *app, const char *id) {
	dock_insert_pin_at(app, id, -1);
}

static void dock_remove_pin(struct bar_app *app, const char *id) {
	if (!app || !app->dock_pins || !id || !id[0]) return;
	for (guint i = 0; i < app->dock_pins->len; i++) {
		const char *p = g_ptr_array_index(app->dock_pins, i);
		if (p && strcmp(p, id) == 0) {
			g_ptr_array_remove_index(app->dock_pins, i);
			save_dock_pins(app);
			dock_update_pin_cnt_label(app);
			rebuild_dock_icons(app);
			update_dock_layout_and_input(app);
			break;
		}
	}
}

static GAppInfo *dock_find_app_info_by_id(const char *id) {
	if (!id || !id[0] || strcmp(id, "__tiny_files__") == 0) return NULL;
	GList *all = g_app_info_get_all();
	GAppInfo *res = NULL;
	for (GList *l = all; l; l = l->next) {
		GAppInfo *info = G_APP_INFO(l->data);
		const char *did = g_app_info_get_id(info);
		if (did && strcmp(did, id) == 0) {
			res = g_object_ref(info);
			break;
		}
	}
	g_list_free_full(all, g_object_unref);
	return res;
}

static char *dock_match_id_for_win(const struct win_entry *w) {
	if (!w) return NULL;
	char *aid_l = w->app_id ? g_ascii_strdown(w->app_id, -1) : g_strdup("");
	char *ttl_l = w->title ? g_ascii_strdown(w->title, -1) : g_strdup("");
	if (strstr(aid_l, "kasumi-files") || strstr(aid_l, "tinyniri.files") ||
			strstr(aid_l, "tiny_files") || strstr(ttl_l, "tiny files")) {
		g_free(aid_l);
		g_free(ttl_l);
		return g_strdup("__tiny_files__");
	}
	char *matched = NULL;
	GList *all = g_app_info_get_all();
	for (GList *l = all; l && !matched; l = l->next) {
		GAppInfo *info = G_APP_INFO(l->data);
		const char *did = g_app_info_get_id(info);
		if (!did) continue;
		const char *exec = g_app_info_get_executable(info);
		const char *wm = G_IS_DESKTOP_APP_INFO(info)
			? g_desktop_app_info_get_startup_wm_class(G_DESKTOP_APP_INFO(info)) : NULL;
		const char *dn = g_app_info_get_display_name(info);
		char *did_l = g_ascii_strdown(did, -1);
		if (g_str_has_suffix(did_l, ".desktop")) did_l[strlen(did_l) - 8] = '\0';
		char *exec_b = exec ? g_path_get_basename(exec) : NULL;
		char *exec_l = exec_b ? g_ascii_strdown(exec_b, -1) : NULL;
		char *wm_l = wm ? g_ascii_strdown(wm, -1) : NULL;
		char *dn_l = dn ? g_ascii_strdown(dn, -1) : NULL;
		bool hit = false;
		if (aid_l[0]) {
			if (strcmp(did_l, aid_l) == 0 ||
					(wm_l && strcmp(wm_l, aid_l) == 0) ||
					(exec_l && strcmp(exec_l, aid_l) == 0) ||
					(dn_l && strcmp(dn_l, aid_l) == 0)) {
				hit = true;
			}
		}
		if (!hit && ttl_l[0] && dn_l && dn_l[0] && strlen(dn_l) >= 3 && strstr(ttl_l, dn_l)) {
			hit = true;
		}
		if (hit) matched = g_strdup(did);
		g_free(did_l);
		g_free(exec_b);
		g_free(exec_l);
		g_free(wm_l);
		g_free(dn_l);
	}
	g_list_free_full(all, g_object_unref);
	g_free(aid_l);
	g_free(ttl_l);
	return matched;
}

static GtkWidget *dock_make_icon_for_id(struct bar_app *app, const char *id,
		const struct win_entry *fallback_win, int px) {
	if (id && strcmp(id, "__tiny_files__") == 0) {
		return make_vector_icon_ex(app, NULL, SVG_FOLDER, px, ICON_PRIMARY, false);
	}
	GAppInfo *info = dock_find_app_info_by_id(id);
	if (info) {
		GIcon *gi = g_app_info_get_icon(info);
		GtkWidget *img = gi
			? gtk_image_new_from_gicon(gi)
			: gtk_image_new_from_icon_name("application-x-executable");
		gtk_image_set_pixel_size(GTK_IMAGE(img), px);
		g_object_unref(info);
		return img;
	}
	if (fallback_win) {
		return make_app_icon_widget(app, fallback_win->app_id, fallback_win->title, px);
	}
	GtkWidget *img = gtk_image_new_from_icon_name("application-x-executable");
	gtk_image_set_pixel_size(GTK_IMAGE(img), px);
	return img;
}

static void dock_launch_app_id(struct bar_app *app, const char *id) {
	if (!id || !id[0]) return;
	if (strcmp(id, "__tiny_files__") == 0) {
		spawn_tiny_files();
		return;
	}
	GAppInfo *info = dock_find_app_info_by_id(id);
	if (info) {
		GdkDisplay *disp = gdk_display_get_default();
		GdkAppLaunchContext *ctx = disp ? gdk_display_get_app_launch_context(disp) : NULL;
		GError *err = NULL;
		if (!g_app_info_launch(info, NULL, G_APP_LAUNCH_CONTEXT(ctx), &err)) {
			if (err) g_error_free(err);
		}
		if (ctx) g_object_unref(ctx);
		g_object_unref(info);
	}
	(void)app;
}

static void on_dock_item_enter(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)x; (void)y;
	struct bar_app *app = data;
	GtkWidget *btn = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	const char *tip = g_object_get_data(G_OBJECT(btn), "dock-tip");
	if (!tip || !tip[0] || !app->dock_tip_card || !app->dock_tip_lbl || !app->dock_fixed) return;
	gtk_label_set_text(GTK_LABEL(app->dock_tip_lbl), tip);
	gtk_widget_set_visible(app->dock_tip_card, TRUE);

	graphene_rect_t b = GRAPHENE_RECT_INIT_ZERO;
	if (gtk_widget_compute_bounds(btn, app->dock_fixed, &b)) {
		GtkRequisition nat = {0};
		gtk_widget_get_preferred_size(app->dock_tip_card, NULL, &nat);
		int tw = nat.width > 0 ? nat.width : 80;
		int th = nat.height > 0 ? nat.height : 26;
		int tx = (int)lroundf(b.origin.x + b.size.width * 0.5f - (float)tw * 0.5f);
		int ty = app->dock_bar_y - th - 12;
		int ow = (app->out_w > 0) ? app->out_w : 1280;
		if (tx < 8) tx = 8;
		if (tx + tw > ow - 8) tx = ow - tw - 8;
		if (ty < 4) ty = 4;
		gtk_fixed_move(GTK_FIXED(app->dock_fixed), app->dock_tip_card, tx, ty);
	}
}

static void on_dock_item_leave(GtkEventControllerMotion *ctrl, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	if (app->dock_tip_card) gtk_widget_set_visible(app->dock_tip_card, FALSE);
}

static void on_dock_item_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *win_id = g_object_get_data(G_OBJECT(btn), "dock-win-id");
	const char *app_id = g_object_get_data(G_OBJECT(btn), "dock-app-id");
	if (app->dock_drawer_open) set_dock_drawer_open(app, false);
	if (win_id && win_id[0]) {
		char *cmd = g_strdup_printf("FOCUS %s\n", win_id);
		ipc_send(app, cmd);
		g_free(cmd);
		return;
	}
	if (app_id && app_id[0]) {
		dock_launch_app_id(app, app_id);
	}
}

static void on_dock_ctx_pin_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (app->dock_ctx_pop) gtk_popover_popdown(GTK_POPOVER(app->dock_ctx_pop));
	if (!app->dock_ctx_app_id) return;
	if (dock_is_pinned(app, app->dock_ctx_app_id)) {
		dock_remove_pin(app, app->dock_ctx_app_id);
	} else {
		dock_add_pin(app, app->dock_ctx_app_id);
	}
}

static void on_dock_ctx_open_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (app->dock_ctx_pop) gtk_popover_popdown(GTK_POPOVER(app->dock_ctx_pop));
	if (app->dock_ctx_app_id) dock_launch_app_id(app, app->dock_ctx_app_id);
}

static void on_dock_ctx_close_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (app->dock_ctx_pop) gtk_popover_popdown(GTK_POPOVER(app->dock_ctx_pop));
	if (app->dock_ctx_win_id && app->dock_ctx_win_id[0]) {
		char *cmd = g_strdup_printf("CLOSE %s\n", app->dock_ctx_win_id);
		ipc_send(app, cmd);
		g_free(cmd);
	}
}

static void on_dock_item_right_click(GtkGestureClick *g, int n_press, double x, double y, gpointer data) {
	(void)n_press; (void)x; (void)y;
	struct bar_app *app = data;
	GtkWidget *btn = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
	const char *app_id = g_object_get_data(G_OBJECT(btn), "dock-app-id");
	const char *win_id = g_object_get_data(G_OBJECT(btn), "dock-win-id");
	if (app->dock_tip_card) gtk_widget_set_visible(app->dock_tip_card, FALSE);

	g_free(app->dock_ctx_app_id);
	g_free(app->dock_ctx_win_id);
	app->dock_ctx_app_id = g_strdup(app_id ? app_id : "");
	app->dock_ctx_win_id = g_strdup(win_id ? win_id : "");

	if (app->dock_ctx_pop) {
		gtk_widget_unparent(app->dock_ctx_pop);
		app->dock_ctx_pop = NULL;
	}
	GtkWidget *pop = gtk_popover_new();
	gtk_popover_set_has_arrow(GTK_POPOVER(pop), FALSE);
	gtk_popover_set_position(GTK_POPOVER(pop), GTK_POS_TOP);
	gtk_widget_add_css_class(pop, "dock-ctx");

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	if (app_id && app_id[0]) {
		bool pinned = dock_is_pinned(app, app_id);
		GtkWidget *pin_b = gtk_button_new_with_label(
			pinned ? TR("从任务栏取消固定", "Unpin from Dock")
			       : TR("固定到任务栏", "Pin to Dock"));
		gtk_widget_add_css_class(pin_b, "dock-ctx-btn");
		g_signal_connect(pin_b, "clicked", G_CALLBACK(on_dock_ctx_pin_clicked), app);
		gtk_box_append(GTK_BOX(box), pin_b);

		GtkWidget *open_b = gtk_button_new_with_label(
			(win_id && win_id[0]) ? TR("新建窗口", "New Window")
			                      : TR("打开应用", "Open"));
		gtk_widget_add_css_class(open_b, "dock-ctx-btn");
		g_signal_connect(open_b, "clicked", G_CALLBACK(on_dock_ctx_open_clicked), app);
		gtk_box_append(GTK_BOX(box), open_b);
	}
	if (win_id && win_id[0]) {
		GtkWidget *close_b = gtk_button_new_with_label(TR("关闭窗口", "Close Window"));
		gtk_widget_add_css_class(close_b, "dock-ctx-btn");
		gtk_widget_add_css_class(close_b, "dock-ctx-danger");
		g_signal_connect(close_b, "clicked", G_CALLBACK(on_dock_ctx_close_clicked), app);
		gtk_box_append(GTK_BOX(box), close_b);
	}

	gtk_popover_set_child(GTK_POPOVER(pop), box);
	gtk_widget_set_parent(pop, btn);
	app->dock_ctx_pop = pop;
	gtk_popover_popup(GTK_POPOVER(pop));
}

static GdkContentProvider *on_drawer_drag_prepare(GtkDragSource *src, double x, double y, gpointer data);
static void on_drawer_drag_begin(GtkDragSource *src, GdkDrag *drag, gpointer data);
static void on_drawer_drag_end(GtkDragSource *src, GdkDrag *drag, gboolean delete_data, gpointer data);

static GtkWidget *dock_build_slot(struct bar_app *app, const char *app_id,
		const char *label, const char *win_id, bool running, bool focused,
		const struct win_entry *fallback_win) {
	GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_valign(col, GTK_ALIGN_CENTER);
	gtk_widget_set_halign(col, GTK_ALIGN_CENTER);

	GtkWidget *btn = gtk_button_new();
	gtk_widget_add_css_class(btn, "dock-item");
	gtk_button_set_child(GTK_BUTTON(btn), dock_make_icon_for_id(app, app_id, fallback_win, 38));
	g_object_set_data_full(G_OBJECT(btn), "dock-app-id", g_strdup(app_id ? app_id : ""), g_free);
	g_object_set_data_full(G_OBJECT(btn), "dock-win-id", g_strdup(win_id ? win_id : ""), g_free);
	g_object_set_data_full(G_OBJECT(btn), "dock-tip", g_strdup(label ? label : ""), g_free);
	g_signal_connect(btn, "clicked", G_CALLBACK(on_dock_item_clicked), app);

	GtkEventController *mot = gtk_event_controller_motion_new();
	g_signal_connect(mot, "enter", G_CALLBACK(on_dock_item_enter), app);
	g_signal_connect(mot, "leave", G_CALLBACK(on_dock_item_leave), app);
	gtk_widget_add_controller(btn, mot);

	GtkGesture *rclick = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(rclick), 3);
	g_signal_connect(rclick, "pressed", G_CALLBACK(on_dock_item_right_click), app);
	gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(rclick));

	if (app_id && app_id[0]) {
		char *drag_id = g_strdup(app_id);
		g_object_set_data_full(G_OBJECT(btn), "dock-drag-id", drag_id, g_free);
		GtkDragSource *ds = gtk_drag_source_new();
		gtk_drag_source_set_actions(ds, GDK_ACTION_COPY);
		g_object_set_data(G_OBJECT(ds), "dock-app", app);
		g_signal_connect(ds, "prepare", G_CALLBACK(on_drawer_drag_prepare), drag_id);
		g_signal_connect(ds, "drag-begin", G_CALLBACK(on_drawer_drag_begin),
			gtk_button_get_child(GTK_BUTTON(btn)));
		g_signal_connect(ds, "drag-end", G_CALLBACK(on_drawer_drag_end), app);
		gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(ds));
	}

	GtkWidget *ind_wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_halign(ind_wrap, GTK_ALIGN_CENTER);
	gtk_widget_add_css_class(ind_wrap, "dock-ind-wrap");
	GtkWidget *ind = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(ind, focused ? "dock-ind-focus" : (running ? "dock-ind-run" : "dock-ind-none"));
	gtk_box_append(GTK_BOX(ind_wrap), ind);

	gtk_box_append(GTK_BOX(col), btn);
	gtk_box_append(GTK_BOX(col), ind_wrap);
	g_object_set_data(G_OBJECT(col), "dock-btn", btn);
	gtk_widget_add_css_class(btn, "dock-mag-0");
	return col;
}

static void rebuild_dock_icons(struct bar_app *app) {
	if (!app || !app->dock_pins_box) return;
	if (app->dock_ctx_pop) {
		gtk_widget_unparent(app->dock_ctx_pop);
		app->dock_ctx_pop = NULL;
	}
	GtkWidget *child;
	while ((child = gtk_widget_get_first_child(app->dock_pins_box)) != NULL) {
		gtk_box_remove(GTK_BOX(app->dock_pins_box), child);
	}
	if (!app->dock_pins) load_dock_pins(app);

	GPtrArray *used_win_idx = g_ptr_array_new();
	/* 1. Pinned apps */
	for (guint i = 0; i < app->dock_pins->len; i++) {
		const char *pid = g_ptr_array_index(app->dock_pins, i);
		if (!pid || !pid[0]) continue;
		const char *label = NULL;
		if (strcmp(pid, "__tiny_files__") == 0) {
			label = TR("文件管理", "Files");
		} else {
			GAppInfo *info = dock_find_app_info_by_id(pid);
			static char lbl_buf[128];
			if (info) {
				snprintf(lbl_buf, sizeof(lbl_buf), "%s",
					g_app_info_get_display_name(info) ? g_app_info_get_display_name(info) : pid);
				label = lbl_buf;
				g_object_unref(info);
			} else {
				label = pid;
			}
		}

		bool running = false;
		bool focused = false;
		const char *target_win_id = NULL;
		const struct win_entry *match_win = NULL;
		if (app->pending_wins) {
			for (guint j = 0; j < app->pending_wins->len; j++) {
				struct win_entry *w = g_ptr_array_index(app->pending_wins, j);
				char *wid_app = dock_match_id_for_win(w);
				if (wid_app && strcmp(wid_app, pid) == 0) {
					running = true;
					g_ptr_array_add(used_win_idx, GUINT_TO_POINTER(j + 1));
					if (!target_win_id || w->focused) {
						target_win_id = w->id;
						match_win = w;
					}
					if (w->focused) focused = true;
				}
				g_free(wid_app);
			}
		}
		gtk_box_append(GTK_BOX(app->dock_pins_box),
			dock_build_slot(app, pid, label, target_win_id, running, focused, match_win));
	}

	/* 2. Unpinned running windows */
	if (app->pending_wins) {
		for (guint j = 0; j < app->pending_wins->len; j++) {
			bool matched = false;
			for (guint k = 0; k < used_win_idx->len; k++) {
				if (GPOINTER_TO_UINT(g_ptr_array_index(used_win_idx, k)) == j + 1) {
					matched = true;
					break;
				}
			}
			if (matched) continue;
			struct win_entry *w = g_ptr_array_index(app->pending_wins, j);
			char *app_id = dock_match_id_for_win(w);
			const char *tip = (w->title && w->title[0]) ? w->title
				: ((w->app_id && w->app_id[0]) ? w->app_id : "App");
			gtk_box_append(GTK_BOX(app->dock_pins_box),
				dock_build_slot(app, app_id, tip, w->id, true, w->focused, w));
			g_free(app_id);
		}
	}
	g_ptr_array_free(used_win_idx, TRUE);
	update_dock_layout_and_input(app);
}

static void sync_dock_drawer_morph(struct bar_app *app);

static void update_dock_layout_and_input(struct bar_app *app) {
	if (!app || !app->dock_win || !app->dock_shell || !app->dock_fixed) return;
	if (!app->dock_enabled) {
		gtk_widget_set_visible(app->dock_shell, FALSE);
		if (app->dock_drawer_card) gtk_widget_set_visible(app->dock_drawer_card, FALSE);
		if (app->dock_tip_card) gtk_widget_set_visible(app->dock_tip_card, FALSE);
		ipc_send(app, "DOCK_BLUR 0\n");
		update_surface_input_rect(app->dock_win, 0, 0, 0, 0);
		return;
	}

	gtk_widget_set_visible(app->dock_shell, TRUE);
	int ow = (app->out_w > 0) ? app->out_w : 1280;
	int oh = (app->out_h > 0) ? app->out_h : 720;
	int top_inset = 42; /* BAR_TOP + BAR_HEIGHT */
	int win_h = (oh > top_inset + 200) ? (oh - top_inset) : oh;

	int bw = ow;
	int bh = 48;
	int bx = 0;
	int by = win_h - bh;

	if (app->dock_style == 1) {
		/* macOS Liquid Glass floating centered capsule Dock */
		gtk_widget_add_css_class(app->dock_shell, "dock-shell-glass");
		if (app->dock_drawer_card) gtk_widget_add_css_class(app->dock_drawer_card, "dock-drawer-glass");
		int n_items = 2;
		if (app->dock_pins_box) {
			n_items = 0;
			for (GtkWidget *c = gtk_widget_get_first_child(app->dock_pins_box);
					c; c = gtk_widget_get_next_sibling(c)) {
				if (gtk_widget_get_visible(c)) n_items++;
			}
			if (n_items < 1) n_items = 1;
		}
		int r = clamp_int(app->dock_glass_radius, 0, 28);
		double blur_a = clamp_d(app->dock_glass_blur, 0.0, 1.0);
		/* Measure exact intrinsic width of dock contents (no stale hardcoded per-icon width) */
		GtkWidget *dock_inner_m = gtk_widget_get_first_child(app->dock_shell);
		gtk_widget_set_size_request(app->dock_shell, -1, 64);
		int nat_w = 0;
		if (dock_inner_m) {
			gtk_widget_measure(dock_inner_m, GTK_ORIENTATION_HORIZONTAL, -1, NULL, &nat_w, NULL, NULL);
		}
		if (nat_w > 0) {
			bw = nat_w + 26; /* 12px left/right CSS padding + 1px left/right border */
		} else {
			bw = n_items * 54 + 84;
		}
		if (bw > ow - 48) bw = ow - 48;
		if (bw < 150) bw = 150;
		bh = 64;
		bx = (ow - bw) / 2;
		by = win_h - bh - 11;
		if (blur_a > 0.01) {
			char blur_cmd[96];
			snprintf(blur_cmd, sizeof(blur_cmd), "DOCK_BLUR %d %d %d %d %d %.3f\n",
				bx, top_inset + by, bw, bh, r, blur_a);
			ipc_send(app, blur_cmd);
		} else {
			ipc_send(app, "DOCK_BLUR 0\n");
		}
		ipc_send(app, "DOCK_INSET 80\n");
	} else {
		gtk_widget_remove_css_class(app->dock_shell, "dock-shell-glass");
		if (app->dock_drawer_card) gtk_widget_remove_css_class(app->dock_drawer_card, "dock-drawer-glass");
		ipc_send(app, "DOCK_BLUR 0\n");
		ipc_send(app, "DOCK_INSET 48\n");
	}

	/* Also center icons vertically inside floating Liquid Glass Dock */
	GtkWidget *dock_inner = gtk_widget_get_first_child(app->dock_shell);
	if (dock_inner) {
		if (app->dock_style == 1) {
			gtk_widget_set_valign(dock_inner, GTK_ALIGN_CENTER);
			gtk_widget_set_margin_bottom(dock_inner, 0);
		} else {
			gtk_widget_set_valign(dock_inner, GTK_ALIGN_END);
			gtk_widget_set_margin_bottom(dock_inner, 2);
		}
	}

	if (by < 8) by = 8;
	app->dock_bar_x = bx;
	app->dock_bar_y = by;
	app->dock_bar_w = bw;
	app->dock_bar_h = bh;
	gtk_widget_set_size_request(app->dock_shell, bw, bh);
	gtk_fixed_move(GTK_FIXED(app->dock_fixed), app->dock_shell, bx, by);

	GdkSurface *surf = gtk_native_get_surface(GTK_NATIVE(app->dock_win));
	if (!surf) return;
	/* Include generous headroom for hover magnification */
	cairo_rectangle_int_t rc_bar = {bx > 16 ? bx - 16 : 0, by - 18, bw + 32, bh + 28};
	cairo_region_t *reg = cairo_region_create_rectangle(&rc_bar);

	if (app->dock_drawer_open && app->dock_drawer_card) {
		int gap = (app->dock_style == 1) ? 14 : 0;
		int dw = 740;
		int dh = 440;
		if (dw > ow - 48) dw = ow - 48;
		if (dh > win_h - bh - gap - 36) dh = win_h - bh - gap - 36;
		if (dh < 220) dh = 220;
		int dx = (ow - dw) / 2;
		int dy = by - dh - gap;
		if (dy < 8) dy = 8;
		app->dock_drw_x = dx;
		app->dock_drw_y = dy;
		app->dock_drw_w = dw;
		app->dock_drw_h = dh;
		if (app->dock_drw_tick_id == 0 && gtk_widget_get_visible(app->dock_drawer_card)) {
			app->dd_cw = (double)dw;
			app->dd_ch = (double)dh;
			app->dd_x = app->dd_tx = (double)dx;
			app->dd_y = app->dd_ty = (double)dy;
			app->dd_w = app->dd_tw = (double)dw;
			app->dd_h = app->dd_th = (double)dh;
			app->dd_r = app->dd_tr = (app->dock_style == 1) ? 24.0 : 28.0;
			app->dd_alpha = 1.0;
			app->dd_genie_p = 1.0;
			sync_dock_drawer_morph(app);
		}
		cairo_rectangle_int_t rc_drw = {dx, dy, dw, dh};
		cairo_region_union_rectangle(reg, &rc_drw);
	} else if (app->dock_drawer_card && app->dock_drw_tick_id == 0) {
		gtk_widget_set_visible(app->dock_drawer_card, FALSE);
	}

	gdk_surface_set_input_region(surf, reg);
	cairo_region_destroy(reg);
}

static void on_dock_drawer_fade_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (app->dock_style == 1) {
		/* Glass drawer stays translucent; use a very gentle dark bottom scrim */
		cairo_pattern_t *pat = cairo_pattern_create_linear(0.0, 0.0, 0.0, (double)h);
		cairo_pattern_add_color_stop_rgba(pat, 0.0, 0.06, 0.09, 0.13, 0.0);
		cairo_pattern_add_color_stop_rgba(pat, 1.0, 0.06, 0.09, 0.13, 0.36);
		cairo_set_source(cr, pat);
		cairo_rectangle(cr, 0.0, 0.0, (double)w, (double)h);
		cairo_fill(cr);
		cairo_pattern_destroy(pat);
		return;
	}
	const struct m3_palette *m = &app->m3;
	cairo_pattern_t *pat = cairo_pattern_create_linear(0.0, 0.0, 0.0, (double)h);
	cairo_pattern_add_color_stop_rgba(pat, 0.0, m->surface[0], m->surface[1], m->surface[2], 0.0);
	cairo_pattern_add_color_stop_rgba(pat, 0.65, m->surface[0], m->surface[1], m->surface[2], 0.72);
	cairo_pattern_add_color_stop_rgba(pat, 1.0, m->surface[0], m->surface[1], m->surface[2], 1.0);
	cairo_set_source(cr, pat);
	cairo_rectangle(cr, 0.0, 0.0, (double)w, (double)h);
	cairo_fill(cr);
	cairo_pattern_destroy(pat);
}

static void sync_dock_drawer_morph(struct bar_app *app) {
	if (!app || !app->dock_drawer_card || !app->dock_fixed) return;
	int ix = app->dock_drw_x;
	int cw = (app->dock_drw_w > 1) ? app->dock_drw_w : (int)lround(app->dd_cw);
	int ch = (app->dock_drw_h > 1) ? app->dock_drw_h : (int)lround(app->dd_ch);
	if (cw < 2) cw = 2;
	if (ch < 2) ch = 2;

	/* Pure 1:1 vertical slide-up from the Dock's top edge (zero scaling, zero jaggies) */
	double p = clamp_d(app->dd_genie_p, 0.0, 1.0);
	double e = 1.0 - pow(1.0 - p, 3.0); /* smooth ease-out cubic */
	double slide_dist = 28.0;
	int iy = app->dock_drw_y + (int)lround((1.0 - e) * slide_dist);
	double alpha = e;

	if (app->dock_style == 1) {
		static const double glass_rgb[3] = {0.075, 0.105, 0.148};
		double bg_a = (app->bar_glass ? 0.80 : 0.66) * alpha;
		tiny_morph_bin_set_bg(app->dock_drawer_card, glass_rgb, bg_a);
		tiny_morph_bin_set_border(app->dock_drawer_card, 1.0, 1.0, 1.0, 0.20 * alpha, 1.0);
		if (!app->bar_glass && app->island_phase == ANIM_HIDDEN) {
			if (alpha > 0.02) {
				char cmd[96];
				snprintf(cmd, sizeof(cmd), "ISLAND_BLUR %d %d %d %d %d %.3f\n",
					ix, 36 + iy, cw, ch, (int)lround(app->dd_r),
					clamp_d(app->dock_glass_blur * alpha, 0.0, 1.0));
				ipc_send(app, cmd);
			} else {
				ipc_send(app, "ISLAND_BLUR 0\n");
			}
		}
	} else {
		tiny_morph_bin_set_bg(app->dock_drawer_card, app->m3.surface, 1.0 * alpha);
		tiny_morph_bin_set_border(app->dock_drawer_card, 0.0, 0.0, 0.0, 0.0, 0.0);
	}

	tiny_morph_bin_set_node_cache(app->dock_drawer_card, app->dock_drw_tick_id != 0);
	gtk_fixed_move(GTK_FIXED(app->dock_fixed), app->dock_drawer_card, (double)ix, (double)iy);
	tiny_morph_bin_update(app->dock_drawer_card, cw, ch, cw, ch, app->dd_r, alpha);
}

static gboolean on_dock_drawer_anim_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data) {
	(void)widget;
	struct bar_app *app = data;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	gint64 nom_us = bar_nom_dt_us(app);
	gint64 dt_us = (app->dock_drw_last_us > 0) ? (now_us - app->dock_drw_last_us) : nom_us;
	if (dt_us <= 0 || dt_us > nom_us * 3) dt_us = nom_us;
	if (dt_us > 33333) dt_us = 33333;
	app->dock_drw_last_us = now_us;
	double dt = (double)dt_us / 1000000.0;

	double dur = app->dock_drawer_open ? 0.22 : 0.18;
	double step = dt / dur;
	if (app->dock_drawer_open) {
		app->dd_genie_p += step;
		if (app->dd_genie_p >= 1.0) app->dd_genie_p = 1.0;
	} else {
		app->dd_genie_p -= step;
		if (app->dd_genie_p <= 0.0) app->dd_genie_p = 0.0;
	}
	app->dd_alpha = app->dd_genie_p;

	bool settled = app->dock_drawer_open
		? (app->dd_genie_p >= 1.0)
		: (app->dd_genie_p <= 0.0);

	if (settled) {
		app->dock_drw_tick_id = 0;
		app->dock_drw_last_us = 0;
		sync_dock_drawer_morph(app);
		if (!app->dock_drawer_open) {
			gtk_widget_set_visible(app->dock_drawer_card, FALSE);
			sync_bar_glass_blur(app);
			update_dock_layout_and_input(app);
		}
		return G_SOURCE_REMOVE;
	}
	sync_dock_drawer_morph(app);
	return G_SOURCE_CONTINUE;
}

static void set_dock_drawer_open(struct bar_app *app, bool open) {
	if (!app) return;
	if (!app->dock_enabled) open = false;
	if (app->dock_drawer_open == open) return;
	app->dock_drawer_open = open;
	if (app->dock_drawer_btn) {
		if (open) gtk_widget_add_css_class(app->dock_drawer_btn, "dock-drawer-btn-open");
		else gtk_widget_remove_css_class(app->dock_drawer_btn, "dock-drawer-btn-open");
	}
	double target_r = (app->dock_style == 1) ? 24.0 : 28.0;
	app->dd_r = app->dd_tr = target_r;
	if (open) {
		if (app->dock_tip_card) gtk_widget_set_visible(app->dock_tip_card, FALSE);
		populate_dock_drawer(app);
		update_dock_layout_and_input(app);
		app->dd_cw = (double)app->dock_drw_w;
		app->dd_ch = (double)app->dock_drw_h;
		if (app->dock_drw_tick_id == 0) {
			app->dd_genie_p = 0.0;
			app->dd_alpha = 0.0;
		}
		if (app->dock_drawer_card) {
			tiny_morph_bin_invalidate_cache(app->dock_drawer_card, false);
			gtk_widget_set_visible(app->dock_drawer_card, TRUE);
		}
		ipc_send(app, "DOCK_FOCUS\n");
	} else {
		if (app->dock_drw_tick_id == 0) {
			app->dd_genie_p = 1.0;
			app->dd_alpha = 1.0;
		}
		ipc_send(app, "RESTORE_FOCUS\n");
	}
	if (app->dock_drawer_card && app->dock_drw_tick_id == 0) {
		app->dock_drw_last_us = 0;
		app->dock_drw_tick_id = gtk_widget_add_tick_callback(
			app->dock_drawer_card, on_dock_drawer_anim_tick, app, NULL);
	}
	sync_dock_drawer_morph(app);
}

static void on_dock_drawer_btn_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	set_dock_drawer_open(app, !app->dock_drawer_open);
}

static int dock_calc_drop_index(struct bar_app *app, double drop_x, int *out_bar_x) {
	int pin_cnt = app->dock_pins ? (int)app->dock_pins->len : 0;
	int idx = 0;
	double drop_x_fx = drop_x + (double)app->dock_bar_x;
	double bar_x = -1.0;
	int i = 0;
	double prev_right = -1.0;
	GtkWidget *c = app->dock_pins_box ? gtk_widget_get_first_child(app->dock_pins_box) : NULL;
	while (c && i < pin_cnt) {
		graphene_rect_t b = GRAPHENE_RECT_INIT_ZERO;
		if (gtk_widget_compute_bounds(c, app->dock_fixed, &b)) {
			double mid = (double)b.origin.x + (double)b.size.width * 0.5;
			if (drop_x_fx < mid) {
				idx = i;
				bar_x = (prev_right >= 0.0) ? ((prev_right + (double)b.origin.x) * 0.5)
				                            : ((double)b.origin.x - 5.0);
				if (out_bar_x) *out_bar_x = (int)lround(bar_x);
				return idx;
			}
			prev_right = (double)b.origin.x + (double)b.size.width;
			idx = i + 1;
		}
		c = gtk_widget_get_next_sibling(c);
		i++;
	}
	if (prev_right >= 0.0) {
		bar_x = prev_right + 5.0;
	} else if (app->dock_pins_box) {
		graphene_rect_t b = GRAPHENE_RECT_INIT_ZERO;
		if (gtk_widget_compute_bounds(app->dock_pins_box, app->dock_fixed, &b)) {
			bar_x = (double)b.origin.x;
		}
	}
	if (out_bar_x) *out_bar_x = (int)lround(bar_x);
	return idx;
}

static void dock_update_drop_indicator(struct bar_app *app, double drop_x) {
	int bar_x = -1;
	app->dock_drop_idx = dock_calc_drop_index(app, drop_x, &bar_x);
	if (app->dock_drop_bar && app->dock_fixed && bar_x >= 0) {
		int by = app->dock_bar_y + (app->dock_bar_h - 26) / 2;
		gtk_fixed_move(GTK_FIXED(app->dock_fixed), app->dock_drop_bar, bar_x - 1, by);
		gtk_widget_set_visible(app->dock_drop_bar, TRUE);
	}
}

static void dock_set_item_mag_level(GtkWidget *btn, int level) {
	if (level < 0) level = 0;
	if (level > 10) level = 10;
	int prev = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "dock-mag-lvl"));
	if (prev == level) return;
	char old_cls[16], new_cls[16];
	snprintf(old_cls, sizeof(old_cls), "dock-mag-%d", prev);
	snprintf(new_cls, sizeof(new_cls), "dock-mag-%d", level);
	gtk_widget_remove_css_class(btn, old_cls);
	gtk_widget_add_css_class(btn, new_cls);
	g_object_set_data(G_OBJECT(btn), "dock-mag-lvl", GINT_TO_POINTER(level));
}

static void dock_update_magnify(struct bar_app *app, bool active, double shell_x) {
	if (!app || !app->dock_pins_box || !app->dock_shell) return;
	const double R = 76.0;
	GtkWidget *c = gtk_widget_get_first_child(app->dock_pins_box);
	while (c) {
		GtkWidget *btn = g_object_get_data(G_OBJECT(c), "dock-btn");
		if (btn) {
			int lvl = 0;
			if (active) {
				graphene_rect_t b = GRAPHENE_RECT_INIT_ZERO;
				if (gtk_widget_compute_bounds(c, app->dock_shell, &b)) {
					double cx = (double)b.origin.x + (double)b.size.width * 0.5;
					double d = fabs(shell_x - cx);
					if (d < R) {
						double w = 0.5 * (1.0 + cos(G_PI * d / R));
						lvl = (int)lround(pow(w, 1.8) * 10.0);
					}
				}
			}
			dock_set_item_mag_level(btn, lvl);
		}
		c = gtk_widget_get_next_sibling(c);
	}
}

static void on_dock_shell_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)ctrl; (void)y;
	struct bar_app *app = data;
	dock_update_magnify(app, true, x);
}

static void on_dock_shell_leave(GtkEventControllerMotion *ctrl, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	dock_update_magnify(app, false, 0.0);
}

static gboolean on_dock_drop(GtkDropTarget *target, const GValue *value, double x, double y, gpointer data) {
	(void)target; (void)y;
	struct bar_app *app = data;
	if (app->dock_shell) gtk_widget_remove_css_class(app->dock_shell, "dock-shell-drop");
	if (app->dock_drop_bar) gtk_widget_set_visible(app->dock_drop_bar, FALSE);
	if (G_VALUE_HOLDS_STRING(value)) {
		const char *id = g_value_get_string(value);
		if (id && id[0]) {
			int idx = dock_calc_drop_index(app, x, NULL);
			dock_insert_pin_at(app, id, idx);
			return TRUE;
		}
	}
	return FALSE;
}

static GdkDragAction on_dock_drop_enter(GtkDropTarget *target, double x, double y, gpointer data) {
	(void)target; (void)y;
	struct bar_app *app = data;
	if (app->dock_shell) gtk_widget_add_css_class(app->dock_shell, "dock-shell-drop");
	dock_update_drop_indicator(app, x);
	return GDK_ACTION_COPY;
}

static GdkDragAction on_dock_drop_motion(GtkDropTarget *target, double x, double y, gpointer data) {
	(void)target; (void)y;
	struct bar_app *app = data;
	dock_update_drop_indicator(app, x);
	return GDK_ACTION_COPY;
}

static void on_dock_drop_leave(GtkDropTarget *target, gpointer data) {
	(void)target;
	struct bar_app *app = data;
	if (app->dock_shell) gtk_widget_remove_css_class(app->dock_shell, "dock-shell-drop");
	if (app->dock_drop_bar) gtk_widget_set_visible(app->dock_drop_bar, FALSE);
}

static GdkContentProvider *on_drawer_drag_prepare(GtkDragSource *src, double x, double y, gpointer data) {
	(void)x; (void)y;
	const char *app_id = data;
	(void)src;
	if (!app_id || !app_id[0]) return NULL;
	return gdk_content_provider_new_typed(G_TYPE_STRING, app_id);
}

static void on_drawer_drag_begin(GtkDragSource *src, GdkDrag *drag, gpointer data) {
	(void)drag;
	GtkWidget *icon_w = data;
	struct bar_app *app = g_object_get_data(G_OBJECT(src), "dock-app");
	if (app) {
		if (app->active_dock_drag_src) g_object_unref(app->active_dock_drag_src);
		app->active_dock_drag_src = g_object_ref(src);
	}
	if (icon_w) {
		GdkPaintable *pt = gtk_widget_paintable_new(icon_w);
		gtk_drag_source_set_icon(src, pt, 20, 20);
		g_object_unref(pt);
	}
}

static void on_drawer_drag_end(GtkDragSource *src, GdkDrag *drag, gboolean delete_data, gpointer data) {
	(void)drag; (void)delete_data;
	struct bar_app *app = data;
	if (app) {
		if (app->active_dock_drag_src == src) {
			g_object_unref(app->active_dock_drag_src);
			app->active_dock_drag_src = NULL;
		}
		if (app->dock_shell) gtk_widget_remove_css_class(app->dock_shell, "dock-shell-drop");
		if (app->dock_drop_bar) gtk_widget_set_visible(app->dock_drop_bar, FALSE);
	}
}

static void on_drawer_app_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	const char *app_id = g_object_get_data(G_OBJECT(btn), "drawer-app-id");
	set_dock_drawer_open(app, false);
	if (app_id && app_id[0]) dock_launch_app_id(app, app_id);
}

static gboolean __attribute__((unused)) dock_drawer_filter_func(GtkFlowBoxChild *child, gpointer data) {
	struct bar_app *app = data;
	if (!app->dock_drawer_entry) return TRUE;
	const char *q = gtk_editable_get_text(GTK_EDITABLE(app->dock_drawer_entry));
	if (!q || !q[0]) return TRUE;
	const char *hay = g_object_get_data(G_OBJECT(child), "drawer-hay");
	if (!hay) return TRUE;
	char *ql = g_utf8_strdown(q, -1);
	bool ok = (strstr(hay, ql) != NULL);
	g_free(ql);
	return ok;
}

static void __attribute__((unused)) on_dock_drawer_search_changed(GtkEditable *ed, gpointer data) {
	(void)ed;
	struct bar_app *app = data;
	if (app->dock_drawer_flow) gtk_flow_box_invalidate_filter(GTK_FLOW_BOX(app->dock_drawer_flow));
}

static gboolean on_dock_key_pressed(GtkEventControllerKey *ctrl, guint keyval,
		guint keycode, GdkModifierType state, gpointer data) {
	(void)ctrl; (void)keycode; (void)state;
	struct bar_app *app = data;
	if (keyval == GDK_KEY_Escape && app->dock_drawer_open) {
		set_dock_drawer_open(app, false);
		return TRUE;
	}
	return FALSE;
}

static void populate_dock_drawer(struct bar_app *app) {
	if (!app || !app->dock_drawer_flow) return;
	GtkWidget *child;
	while ((child = gtk_widget_get_first_child(app->dock_drawer_flow)) != NULL) {
		gtk_flow_box_remove(GTK_FLOW_BOX(app->dock_drawer_flow), child);
	}

	/* Built-in Files app */
	{
		GtkWidget *btn = gtk_button_new();
		gtk_widget_add_css_class(btn, "dock-app-tile");
		GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
		gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);
		GtkWidget *ico = make_vector_icon_ex(app, NULL, SVG_FOLDER, 50, ICON_PRIMARY, false);
		GtkWidget *lbl = gtk_label_new(TR("文件管理", "Files"));
		gtk_widget_add_css_class(lbl, "dock-app-lbl");
		gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
		gtk_label_set_max_width_chars(GTK_LABEL(lbl), 11);
		gtk_box_append(GTK_BOX(vbox), ico);
		gtk_box_append(GTK_BOX(vbox), lbl);
		gtk_button_set_child(GTK_BUTTON(btn), vbox);
		char *fid = g_strdup("__tiny_files__");
		g_object_set_data_full(G_OBJECT(btn), "drawer-app-id", fid, g_free);
		g_signal_connect(btn, "clicked", G_CALLBACK(on_drawer_app_clicked), app);

		GtkDragSource *ds = gtk_drag_source_new();
		gtk_drag_source_set_actions(ds, GDK_ACTION_COPY);
		g_object_set_data(G_OBJECT(ds), "dock-app", app);
		g_signal_connect(ds, "prepare", G_CALLBACK(on_drawer_drag_prepare), fid);
		g_signal_connect(ds, "drag-begin", G_CALLBACK(on_drawer_drag_begin), ico);
		g_signal_connect(ds, "drag-end", G_CALLBACK(on_drawer_drag_end), app);
		gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(ds));

		GtkWidget *fc = gtk_flow_box_child_new();
		gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(fc), btn);
		g_object_set_data_full(G_OBJECT(fc), "drawer-hay", g_strdup("文件管理 files kasumi-files"), g_free);
		gtk_flow_box_append(GTK_FLOW_BOX(app->dock_drawer_flow), fc);
	}

	GList *all_apps = g_app_info_get_all();
	GPtrArray *visible = g_ptr_array_new();
	for (GList *l = all_apps; l; l = l->next) {
		GAppInfo *info = G_APP_INFO(l->data);
		if (g_app_info_should_show(info)) {
			g_ptr_array_add(visible, g_object_ref(info));
		}
	}
	g_list_free_full(all_apps, g_object_unref);
	g_ptr_array_sort(visible, compare_app_info);

	for (guint i = 0; i < visible->len; i++) {
		GAppInfo *info = g_ptr_array_index(visible, i);
		const char *did = g_app_info_get_id(info);
		if (!did || !did[0]) continue;
		const char *name = g_app_info_get_display_name(info);
		const char *exec = g_app_info_get_executable(info);

		GtkWidget *btn = gtk_button_new();
		gtk_widget_add_css_class(btn, "dock-app-tile");
		GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
		gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);

		GIcon *gicon = g_app_info_get_icon(info);
		GtkWidget *img = gicon
			? gtk_image_new_from_gicon(gicon)
			: gtk_image_new_from_icon_name("application-x-executable");
		gtk_image_set_pixel_size(GTK_IMAGE(img), 50);

		GtkWidget *lbl = gtk_label_new(name ? name : "App");
		gtk_widget_add_css_class(lbl, "dock-app-lbl");
		gtk_label_set_lines(GTK_LABEL(lbl), 1);
		gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
		gtk_label_set_max_width_chars(GTK_LABEL(lbl), 11);

		gtk_box_append(GTK_BOX(vbox), img);
		gtk_box_append(GTK_BOX(vbox), lbl);
		gtk_button_set_child(GTK_BUTTON(btn), vbox);

		char *did_copy = g_strdup(did);
		g_object_set_data_full(G_OBJECT(btn), "drawer-app-id", did_copy, g_free);
		g_signal_connect(btn, "clicked", G_CALLBACK(on_drawer_app_clicked), app);

		GtkDragSource *ds = gtk_drag_source_new();
		gtk_drag_source_set_actions(ds, GDK_ACTION_COPY);
		g_object_set_data(G_OBJECT(ds), "dock-app", app);
		g_signal_connect(ds, "prepare", G_CALLBACK(on_drawer_drag_prepare), did_copy);
		g_signal_connect(ds, "drag-begin", G_CALLBACK(on_drawer_drag_begin), img);
		g_signal_connect(ds, "drag-end", G_CALLBACK(on_drawer_drag_end), app);
		gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(ds));

		char *hay_raw = g_strdup_printf("%s %s %s",
			name ? name : "", exec ? exec : "", did);
		GtkWidget *fc = gtk_flow_box_child_new();
		gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(fc), btn);
		g_object_set_data_full(G_OBJECT(fc), "drawer-hay", g_utf8_strdown(hay_raw, -1), g_free);
		g_free(hay_raw);
		gtk_flow_box_append(GTK_FLOW_BOX(app->dock_drawer_flow), fc);
	}
	g_ptr_array_free(visible, TRUE);
}

static void sync_dock_enabled_state(struct bar_app *app) {
	if (!app) return;
	char msg[32];
	snprintf(msg, sizeof(msg), "DOCK_ENABLED %d\n", app->dock_enabled ? 1 : 0);
	ipc_send(app, msg);
	if (!app->dock_enabled && app->dock_drawer_open) {
		app->dock_drawer_open = false;
	}
	if (app->dock_win) {
		if (app->dock_enabled) {
			gtk_widget_set_visible(app->dock_win, TRUE);
			gtk_window_present(GTK_WINDOW(app->dock_win));
			rebuild_dock_icons(app);
			update_dock_layout_and_input(app);
		} else {
			update_surface_input_rect(app->dock_win, 0, 0, 0, 0);
			gtk_widget_set_visible(app->dock_win, FALSE);
		}
	}
}

static gboolean on_dock_enabled_toggled(GtkSwitch *sw, gboolean state, gpointer user_data) {
	(void)sw;
	struct bar_app *app = user_data;
	app->dock_enabled = state;
	save_bar_settings(app);
	sync_dock_enabled_state(app);
	return FALSE;
}

static void on_dock_reset_pins_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	dock_seed_default_pins(app);
	save_dock_pins(app);
	dock_update_pin_cnt_label(app);
	rebuild_dock_icons(app);
}

static void build_dock_window(struct bar_app *app, GtkApplication *gtk_app) {
	load_dock_pins(app);
	app->dock_win = gtk_application_window_new(gtk_app);
	gtk_window_set_decorated(GTK_WINDOW(app->dock_win), FALSE);
	gtk_window_set_hide_on_close(GTK_WINDOW(app->dock_win), TRUE);
	gtk_window_set_title(GTK_WINDOW(app->dock_win), "__tiny_niri_dock__");
	gtk_window_set_default_size(GTK_WINDOW(app->dock_win), 1280, 680);
	gtk_widget_add_css_class(app->dock_win, "di-overlay-win");

	app->dock_fixed = gtk_fixed_new();
	gtk_window_set_child(GTK_WINDOW(app->dock_win), app->dock_fixed);

	/* Full-width bottom Google/Win-style Taskbar strip */
	app->dock_shell = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(app->dock_shell, "dock-shell");
	gtk_widget_set_valign(app->dock_shell, GTK_ALIGN_CENTER);

	GtkWidget *dock_inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign(dock_inner, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(dock_inner, GTK_ALIGN_END);
	gtk_widget_set_margin_bottom(dock_inner, 2);
	gtk_widget_set_hexpand(dock_inner, TRUE);

	app->dock_drawer_btn = gtk_button_new();
	gtk_widget_add_css_class(app->dock_drawer_btn, "dock-drawer-btn");
	gtk_button_set_child(GTK_BUTTON(app->dock_drawer_btn),
		make_vector_icon(app, NULL, SVG_DOCK_DRAWER, 29, ICON_DOCK_DRAWER));
	g_signal_connect(app->dock_drawer_btn, "clicked", G_CALLBACK(on_dock_drawer_btn_clicked), app);
	gtk_box_append(GTK_BOX(dock_inner), app->dock_drawer_btn);

	GtkWidget *sep = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(sep, "dock-sep");
	gtk_widget_set_valign(sep, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(dock_inner), sep);

	app->dock_pins_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_box_append(GTK_BOX(dock_inner), app->dock_pins_box);
	gtk_box_append(GTK_BOX(app->dock_shell), dock_inner);

	/* Drop target on the Dock capsule so drawer apps can be dragged to pin */
	GtkDropTarget *dt = gtk_drop_target_new(G_TYPE_STRING, GDK_ACTION_COPY);
	g_signal_connect(dt, "enter", G_CALLBACK(on_dock_drop_enter), app);
	g_signal_connect(dt, "motion", G_CALLBACK(on_dock_drop_motion), app);
	g_signal_connect(dt, "leave", G_CALLBACK(on_dock_drop_leave), app);
	g_signal_connect(dt, "drop", G_CALLBACK(on_dock_drop), app);
	gtk_widget_add_controller(app->dock_shell, GTK_EVENT_CONTROLLER(dt));

	/* Distance-based fish-eye magnification on hover */
	GtkEventController *smot = gtk_event_controller_motion_new();
	g_signal_connect(smot, "motion", G_CALLBACK(on_dock_shell_motion), app);
	g_signal_connect(smot, "leave", G_CALLBACK(on_dock_shell_leave), app);
	gtk_widget_add_controller(app->dock_shell, smot);

	/* Insertion indicator line shown while dragging over the Dock */
	app->dock_drop_bar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(app->dock_drop_bar, "dock-drop-bar");
	gtk_widget_set_can_target(app->dock_drop_bar, FALSE);
	gtk_widget_set_visible(app->dock_drop_bar, FALSE);

	/* Floating hover tooltip pill */
	app->dock_tip_card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(app->dock_tip_card, "dock-tip-card");
	app->dock_tip_lbl = gtk_label_new("");
	gtk_box_append(GTK_BOX(app->dock_tip_card), app->dock_tip_lbl);
	gtk_widget_set_visible(app->dock_tip_card, FALSE);

	/* Google Tablet-style App Drawer Card wrapped in Dynamic Island morph container */
	GtkWidget *drw_inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(drw_inner, "dock-drawer-card");

	GtkWidget *handle = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(handle, "dock-drawer-handle");
	gtk_widget_set_halign(handle, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(drw_inner), handle);
	app->dock_drawer_entry = NULL;

	app->dock_drawer_flow = gtk_flow_box_new();
	gtk_widget_add_css_class(app->dock_drawer_flow, "dock-drawer-grid");
	gtk_widget_set_valign(app->dock_drawer_flow, GTK_ALIGN_START);
	gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(app->dock_drawer_flow), 5);
	gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(app->dock_drawer_flow), 5);
	gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(app->dock_drawer_flow), TRUE);
	gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(app->dock_drawer_flow), 12);
	gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(app->dock_drawer_flow), 16);
	gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(app->dock_drawer_flow), GTK_SELECTION_NONE);

	app->dock_drawer_scroll = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(app->dock_drawer_scroll, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(app->dock_drawer_scroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(app->dock_drawer_scroll),
		app->dock_drawer_flow);

	GtkWidget *drw_ov = gtk_overlay_new();
	gtk_widget_set_vexpand(drw_ov, TRUE);
	gtk_overlay_set_child(GTK_OVERLAY(drw_ov), app->dock_drawer_scroll);
	app->dock_drw_fade = gtk_drawing_area_new();
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->dock_drw_fade), 48);
	gtk_widget_set_valign(app->dock_drw_fade, GTK_ALIGN_END);
	gtk_widget_set_hexpand(app->dock_drw_fade, TRUE);
	gtk_widget_set_can_target(app->dock_drw_fade, FALSE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->dock_drw_fade),
		on_dock_drawer_fade_draw, app, NULL);
	gtk_overlay_add_overlay(GTK_OVERLAY(drw_ov), app->dock_drw_fade);

	gtk_box_append(GTK_BOX(drw_inner), drw_ov);

	app->dock_drawer_card = tiny_morph_bin_new(drw_inner);
	gtk_widget_add_css_class(app->dock_drawer_card, "di-card-shell");
	gtk_widget_set_visible(app->dock_drawer_card, FALSE);

	gtk_fixed_put(GTK_FIXED(app->dock_fixed), app->dock_shell, 0, 620);
	gtk_fixed_put(GTK_FIXED(app->dock_fixed), app->dock_drop_bar, 200, 628);
	gtk_fixed_put(GTK_FIXED(app->dock_fixed), app->dock_tip_card, 200, 560);
	gtk_fixed_put(GTK_FIXED(app->dock_fixed), app->dock_drawer_card, 200, 180);

	GtkEventController *dk = gtk_event_controller_key_new();
	g_signal_connect(dk, "key-pressed", G_CALLBACK(on_dock_key_pressed), app);
	gtk_widget_add_controller(app->dock_win, dk);

	rebuild_dock_icons(app);
	gtk_widget_set_visible(app->dock_win, app->dock_enabled);
	if (app->dock_enabled) {
		gtk_window_present(GTK_WINDOW(app->dock_win));
		update_dock_layout_and_input(app);
	}
}

static void about_read_os_pretty_name(char *buf, size_t sz) {
	g_strlcpy(buf, "Arch Linux", sz);
	FILE *fp = fopen("/etc/os-release", "r");
	if (!fp) return;
	char line[256];
	while (fgets(line, sizeof(line), fp)) {
		if (g_str_has_prefix(line, "PRETTY_NAME=")) {
			char *val = line + 12;
			size_t len = strlen(val);
			while (len > 0 && (val[len - 1] == '\n' || val[len - 1] == '\r')) val[--len] = '\0';
			if (len >= 2 && val[0] == '"' && val[len - 1] == '"') {
				val[len - 1] = '\0';
				val++;
			}
			if (val[0]) g_strlcpy(buf, val, sz);
			break;
		}
	}
	fclose(fp);
}

static void about_read_cpu_model(char *buf, size_t sz) {
	g_strlcpy(buf, TR("未知处理器", "Unknown CPU"), sz);
	FILE *fp = fopen("/proc/cpuinfo", "r");
	if (!fp) return;
	char line[256];
	while (fgets(line, sizeof(line), fp)) {
		if (g_str_has_prefix(line, "model name")) {
			char *colon = strchr(line, ':');
			if (colon) {
				char *val = g_strstrip(colon + 1);
				if (val[0]) g_strlcpy(buf, val, sz);
				break;
			}
		}
	}
	fclose(fp);
}

static void about_read_mem_str(char *buf, size_t sz) {
	unsigned long long mem_total_kb = 0, mem_avail_kb = 0;
	FILE *fp = fopen("/proc/meminfo", "r");
	if (fp) {
		char line[256];
		while (fgets(line, sizeof(line), fp)) {
			if (sscanf(line, "MemTotal: %llu kB", &mem_total_kb) == 1) continue;
			if (sscanf(line, "MemAvailable: %llu kB", &mem_avail_kb) == 1) continue;
		}
		fclose(fp);
	}
	if (mem_total_kb > 0) {
		double total_g = (double)mem_total_kb / (1024.0 * 1024.0);
		double used_g = (double)(mem_total_kb > mem_avail_kb ? (mem_total_kb - mem_avail_kb) : 0) / (1024.0 * 1024.0);
		snprintf(buf, sz, "%.1f / %.1f GiB", used_g, total_g);
	} else {
		g_strlcpy(buf, "--", sz);
	}
}

static void about_refresh_labels(struct bar_app *app, GtkWidget *about_card) {
	if (!app || !about_card) return;
	char tmp[256];
	struct utsname uts;
	memset(&uts, 0, sizeof(uts));
	bool has_uts = (uname(&uts) == 0);

	GtkWidget *lbl_host = g_object_get_data(G_OBJECT(about_card), "about-host");
	if (lbl_host) {
		char host[128] = "localhost";
		gethostname(host, sizeof(host) - 1);
		host[sizeof(host) - 1] = '\0';
		gtk_label_set_text(GTK_LABEL(lbl_host), host);
	}
	GtkWidget *lbl_kernel = g_object_get_data(G_OBJECT(about_card), "about-kernel");
	if (lbl_kernel) {
		if (has_uts) snprintf(tmp, sizeof(tmp), "%s (%s)", uts.release, uts.machine);
		else g_strlcpy(tmp, "--", sizeof(tmp));
		gtk_label_set_text(GTK_LABEL(lbl_kernel), tmp);
	}
	GtkWidget *lbl_cpu = g_object_get_data(G_OBJECT(about_card), "about-cpu");
	if (lbl_cpu) {
		about_read_cpu_model(tmp, sizeof(tmp));
		gtk_label_set_text(GTK_LABEL(lbl_cpu), tmp);
	}
	GtkWidget *lbl_mem = g_object_get_data(G_OBJECT(about_card), "about-mem");
	if (lbl_mem) {
		about_read_mem_str(tmp, sizeof(tmp));
		gtk_label_set_text(GTK_LABEL(lbl_mem), tmp);
	}
	GtkWidget *lbl_res = g_object_get_data(G_OBJECT(about_card), "about-res");
	if (lbl_res) {
		snprintf(tmp, sizeof(tmp), "%d × %d @ %d Hz",
			(app->out_w > 0) ? app->out_w : 1920,
			(app->out_h > 0) ? app->out_h : 1080,
			(app->out_mhz > 0) ? (int)lround((double)app->out_mhz / 1000.0) : 60);
		gtk_label_set_text(GTK_LABEL(lbl_res), tmp);
	}
	GtkWidget *lbl_up = g_object_get_data(G_OBJECT(about_card), "about-uptime");
	if (lbl_up) {
		struct sysinfo si;
		if (sysinfo(&si) == 0) {
			long total_min = si.uptime / 60;
			long d = total_min / (60 * 24);
			long h = (total_min / 60) % 24;
			long m = total_min % 60;
			if (d > 0) snprintf(tmp, sizeof(tmp), is_zh_locale() ? "%ld 天 %ld 小时 %ld 分钟" : "%ldd %ldh %ldm", d, h, m);
			else if (h > 0) snprintf(tmp, sizeof(tmp), is_zh_locale() ? "%ld 小时 %ld 分钟" : "%ldh %ldm", h, m);
			else snprintf(tmp, sizeof(tmp), is_zh_locale() ? "%ld 分钟" : "%ldm", m);
		} else {
			g_strlcpy(tmp, "--", sizeof(tmp));
		}
		gtk_label_set_text(GTK_LABEL(lbl_up), tmp);
	}
}

static GtkWidget *make_about_kv_row(const char *key, GtkWidget **out_val) {
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_set_hexpand(row, TRUE);
	GtkWidget *kl = gtk_label_new(key);
	gtk_widget_add_css_class(kl, "di-subtitle");
	gtk_widget_set_halign(kl, GTK_ALIGN_START);
	gtk_widget_set_size_request(kl, 88, -1);
	GtkWidget *vl = gtk_label_new("--");
	gtk_widget_add_css_class(vl, "di-row-title");
	gtk_widget_set_hexpand(vl, TRUE);
	gtk_widget_set_halign(vl, GTK_ALIGN_END);
	gtk_label_set_ellipsize(GTK_LABEL(vl), PANGO_ELLIPSIZE_END);
	gtk_label_set_selectable(GTK_LABEL(vl), TRUE);
	gtk_box_append(GTK_BOX(row), kl);
	gtk_box_append(GTK_BOX(row), vl);
	if (out_val) *out_val = vl;
	return row;
}

static GtkWidget *build_home_page(struct bar_app *app) {
	if (app->bar_glass_alpha <= 0.01) app->bar_glass_alpha = 0.56;
	if (app->bar_glass_radius < 0 || app->bar_glass_radius > 24) app->bar_glass_radius = 12;

	/* Unused legacy telemetry pointers kept NULL */
	app->home_user_lbl = NULL;
	app->home_uptime_lbl = NULL;
	app->home_cpu_lbl = NULL;
	app->home_ram_lbl = NULL;
	app->home_chart_area = NULL;

	GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
	gtk_widget_add_css_class(root, "di-page");
	gtk_widget_set_hexpand(root, TRUE);
	gtk_widget_set_vexpand(root, TRUE);

	/* Left sidebar (Noctalia-style clean category tabs) */
	GtkWidget *nav = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_size_request(nav, 148, -1);
	gtk_widget_set_vexpand(nav, TRUE);

	GtkWidget *nav_title = gtk_label_new(TR("设置", "Settings"));
	gtk_widget_set_halign(nav_title, GTK_ALIGN_START);
	gtk_widget_set_margin_start(nav_title, 10);
	gtk_widget_set_margin_bottom(nav_title, 8);
	gtk_widget_add_css_class(nav_title, "di-hero-num");
	gtk_box_append(GTK_BOX(nav), nav_title);

	app->home_back_btn = gtk_button_new_with_label(TR("← 返回", "← Back"));
	gtk_widget_add_css_class(app->home_back_btn, "di-chip");
	gtk_widget_set_margin_bottom(app->home_back_btn, 4);
	g_signal_connect(app->home_back_btn, "clicked", G_CALLBACK(on_home_back_clicked), app);
	gtk_widget_set_visible(app->home_back_btn, app->bar_style == 1);
	gtk_box_append(GTK_BOX(nav), app->home_back_btn);

	GtkWidget *stk = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(stk), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(stk), 150);
	gtk_widget_set_hexpand(stk, TRUE);
	gtk_widget_set_vexpand(stk, TRUE);

	const char *tab_names[4] = {"appearance", "dock", "display", "about"};
	const char *tab_labels[4] = {
		TR("外观", "Appearance"),
		"Dock",
		TR("显示设置", "Display"),
		TR("关于本机", "About"),
	};
	for (int i = 0; i < 4; i++) {
		GtkWidget *tb = gtk_button_new_with_label(tab_labels[i]);
		gtk_widget_add_css_class(tb, "di-chip");
		if (i == 0) gtk_widget_add_css_class(tb, "di-chip-active");
		GtkWidget *lbl = gtk_button_get_child(GTK_BUTTON(tb));
		if (lbl) gtk_widget_set_halign(lbl, GTK_ALIGN_START);
		g_object_set_data(G_OBJECT(tb), "settings-stack", stk);
		g_object_set_data(G_OBJECT(tb), "settings-page", (gpointer)tab_names[i]);
		g_object_set_data(G_OBJECT(tb), "settings-nav", nav);
		g_signal_connect(tb, "clicked", G_CALLBACK(on_settings_nav_clicked), app);
		gtk_box_append(GTK_BOX(nav), tb);
	}

	/* --- Page 1: Appearance --- */
	GtkWidget *ap_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	GtkWidget *ap_hdr = gtk_label_new(TR("外观", "Appearance"));
	gtk_widget_set_halign(ap_hdr, GTK_ALIGN_START);
	gtk_widget_add_css_class(ap_hdr, "di-title");
	gtk_box_append(GTK_BOX(ap_page), ap_hdr);

	GtkWidget *ap_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(ap_card, "di-tonal-card");

	GtkWidget *theme_seg = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_add_css_class(theme_seg, "di-seg-wrap");
	GtkWidget *moon_b = gtk_button_new();
	gtk_widget_add_css_class(moon_b, "di-chip");
	gtk_widget_add_css_class(moon_b, "di-theme-btn");
	if (!app->is_light_theme) gtk_widget_add_css_class(moon_b, "di-chip-active");
	gtk_button_set_child(GTK_BUTTON(moon_b), make_vector_icon(app, NULL, NULL, 16, ICON_MOON));
	g_signal_connect(moon_b, "clicked", G_CALLBACK(on_settings_moon_clicked), app);
	GtkWidget *sun_b = gtk_button_new();
	gtk_widget_add_css_class(sun_b, "di-chip");
	gtk_widget_add_css_class(sun_b, "di-theme-btn");
	if (app->is_light_theme) gtk_widget_add_css_class(sun_b, "di-chip-active");
	gtk_button_set_child(GTK_BUTTON(sun_b), make_vector_icon(app, NULL, NULL, 16, ICON_SUN));
	g_signal_connect(sun_b, "clicked", G_CALLBACK(on_settings_sun_clicked), app);
	gtk_box_append(GTK_BOX(theme_seg), moon_b);
	gtk_box_append(GTK_BOX(theme_seg), sun_b);
	gtk_box_append(GTK_BOX(ap_card),
		make_setting_row(TR("明暗主题", "Theme Mode"), NULL, theme_seg));

	GtkWidget *glass_sw = gtk_switch_new();
	gtk_switch_set_active(GTK_SWITCH(glass_sw), app->bar_glass);
	g_signal_connect(glass_sw, "state-set", G_CALLBACK(on_bar_glass_toggled), app);
	app->bar_glass_row = make_setting_row(TR("状态栏毛玻璃", "Bar Frosted Glass"), TR("仅对默认样式生效", "Default style only"), glass_sw);
	gtk_box_append(GTK_BOX(ap_card), app->bar_glass_row);

	GtkWidget *r_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *r_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 20.0, 1.0);
	gtk_widget_set_size_request(r_scale, 130, -1);
	gtk_scale_set_draw_value(GTK_SCALE(r_scale), FALSE);
	gtk_range_set_value(GTK_RANGE(r_scale), (double)app->bar_glass_radius);
	char rbuf[16];
	snprintf(rbuf, sizeof(rbuf), "%dpx", app->bar_glass_radius);
	app->bar_glass_r_lbl = gtk_label_new(rbuf);
	gtk_widget_add_css_class(app->bar_glass_r_lbl, "di-subtitle");
	gtk_widget_set_size_request(app->bar_glass_r_lbl, 36, -1);
	g_signal_connect(r_scale, "value-changed", G_CALLBACK(on_bar_glass_radius_changed), app);
	gtk_box_append(GTK_BOX(r_box), r_scale);
	gtk_box_append(GTK_BOX(r_box), app->bar_glass_r_lbl);
	app->bar_glass_r_row = make_setting_row(TR("毛玻璃圆角", "Glass Radius"), NULL, r_box);
	gtk_box_append(GTK_BOX(ap_card), app->bar_glass_r_row);

	GtkWidget *a_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *a_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.10, 0.90, 0.02);
	gtk_widget_set_size_request(a_scale, 130, -1);
	gtk_scale_set_draw_value(GTK_SCALE(a_scale), FALSE);
	gtk_range_set_value(GTK_RANGE(a_scale), app->bar_glass_alpha);
	char abuf[16];
	snprintf(abuf, sizeof(abuf), "%.0f%%", app->bar_glass_alpha * 100.0);
	app->bar_glass_a_lbl = gtk_label_new(abuf);
	gtk_widget_add_css_class(app->bar_glass_a_lbl, "di-subtitle");
	gtk_widget_set_size_request(app->bar_glass_a_lbl, 36, -1);
	g_signal_connect(a_scale, "value-changed", G_CALLBACK(on_bar_glass_alpha_changed), app);
	gtk_box_append(GTK_BOX(a_box), a_scale);
	gtk_box_append(GTK_BOX(a_box), app->bar_glass_a_lbl);
	app->bar_glass_a_row = make_setting_row(TR("毛玻璃透明度", "Glass Opacity"), NULL, a_box);
	gtk_box_append(GTK_BOX(ap_card), app->bar_glass_a_row);

	GtkWidget *b_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *b_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 1.0, 0.02);
	gtk_widget_set_size_request(b_scale, 130, -1);
	gtk_scale_set_draw_value(GTK_SCALE(b_scale), FALSE);
	gtk_range_set_value(GTK_RANGE(b_scale), app->bar_glass_blur);
	char bbuf[16];
	snprintf(bbuf, sizeof(bbuf), "%.0f%%", app->bar_glass_blur * 100.0);
	app->bar_glass_b_lbl = gtk_label_new(bbuf);
	gtk_widget_add_css_class(app->bar_glass_b_lbl, "di-subtitle");
	gtk_widget_set_size_request(app->bar_glass_b_lbl, 36, -1);
	g_signal_connect(b_scale, "value-changed", G_CALLBACK(on_bar_glass_blur_changed), app);
	gtk_box_append(GTK_BOX(b_box), b_scale);
	gtk_box_append(GTK_BOX(b_box), app->bar_glass_b_lbl);
	app->bar_glass_b_row = make_setting_row(TR("毛玻璃模糊度", "Glass Blur"), NULL, b_box);
	gtk_box_append(GTK_BOX(ap_card), app->bar_glass_b_row);
	sync_bar_glass_controls_sensitive(app);

	/* Top Bar Style selector */
	GtkWidget *bs_seg = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_add_css_class(bs_seg, "di-seg-wrap");
	const char *bs_lbls[3] = { TR("默认", "Default"), TR("灵动岛", "Island"), TR("胶囊分段", "Pills") };
	for (int i = 0; i < 3; i++) {
		GtkWidget *sb = gtk_button_new_with_label(bs_lbls[i]);
		gtk_widget_add_css_class(sb, "di-chip");
		if (app->bar_style == i) gtk_widget_add_css_class(sb, "di-chip-active");
		g_object_set_data(G_OBJECT(sb), "bar-style", GINT_TO_POINTER(i));
		g_signal_connect(sb, "clicked", G_CALLBACK(on_bar_style_btn_clicked), app);
		app->bar_style_btns[i] = sb;
		gtk_box_append(GTK_BOX(bs_seg), sb);
	}
	gtk_box_append(GTK_BOX(ap_card),
		make_setting_row(TR("状态栏样式", "Bar Style"), NULL, bs_seg));

	gtk_box_append(GTK_BOX(ap_page), ap_card);
	gtk_stack_add_named(GTK_STACK(stk), ap_page, "appearance");

	/* --- Page 2: Dock --- */
	GtkWidget *dk_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	GtkWidget *dk_hdr = gtk_label_new("Dock");
	gtk_widget_set_halign(dk_hdr, GTK_ALIGN_START);
	gtk_widget_add_css_class(dk_hdr, "di-title");
	gtk_box_append(GTK_BOX(dk_page), dk_hdr);

	GtkWidget *dk_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(dk_card, "di-tonal-card");

	GtkWidget *dock_sw = gtk_switch_new();
	gtk_switch_set_active(GTK_SWITCH(dock_sw), app->dock_enabled);
	g_signal_connect(dock_sw, "state-set", G_CALLBACK(on_dock_enabled_toggled), app);
	gtk_box_append(GTK_BOX(dk_card),
		make_setting_row(TR("启用 Dock", "Enable Dock"), NULL, dock_sw));

	/* Dock Style selector: Default full-width vs macOS Liquid Glass */
	GtkWidget *ds_seg = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_add_css_class(ds_seg, "di-seg-wrap");
	const char *ds_lbls[2] = { TR("默认任务栏", "Taskbar"), TR("悬浮", "Floating") };
	for (int i = 0; i < 2; i++) {
		GtkWidget *db = gtk_button_new_with_label(ds_lbls[i]);
		gtk_widget_add_css_class(db, "di-chip");
		if (app->dock_style == i) gtk_widget_add_css_class(db, "di-chip-active");
		g_object_set_data(G_OBJECT(db), "dock-style", GINT_TO_POINTER(i));
		g_signal_connect(db, "clicked", G_CALLBACK(on_dock_style_btn_clicked), app);
		app->dock_style_btns[i] = db;
		gtk_box_append(GTK_BOX(ds_seg), db);
	}
	gtk_box_append(GTK_BOX(dk_card),
		make_setting_row(TR("Dock 样式", "Dock Style"), NULL, ds_seg));

	/* Liquid Glass Dock sliders (radius / opacity / blur) */
	GtkWidget *dr_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *dr_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 28.0, 1.0);
	gtk_widget_set_size_request(dr_scale, 130, -1);
	gtk_scale_set_draw_value(GTK_SCALE(dr_scale), FALSE);
	gtk_range_set_value(GTK_RANGE(dr_scale), (double)app->dock_glass_radius);
	char drbuf[16];
	snprintf(drbuf, sizeof(drbuf), "%dpx", app->dock_glass_radius);
	app->dock_glass_r_lbl = gtk_label_new(drbuf);
	gtk_widget_add_css_class(app->dock_glass_r_lbl, "di-subtitle");
	gtk_widget_set_size_request(app->dock_glass_r_lbl, 38, -1);
	g_signal_connect(dr_scale, "value-changed", G_CALLBACK(on_dock_glass_radius_changed), app);
	gtk_box_append(GTK_BOX(dr_box), dr_scale);
	gtk_box_append(GTK_BOX(dr_box), app->dock_glass_r_lbl);
	gtk_box_append(GTK_BOX(dk_card),
		make_setting_row(TR("玻璃圆角", "Glass Radius"), NULL, dr_box));

	GtkWidget *da_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *da_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.06, 0.85, 0.02);
	gtk_widget_set_size_request(da_scale, 130, -1);
	gtk_scale_set_draw_value(GTK_SCALE(da_scale), FALSE);
	gtk_range_set_value(GTK_RANGE(da_scale), app->dock_glass_alpha);
	char dabuf[16];
	snprintf(dabuf, sizeof(dabuf), "%.0f%%", app->dock_glass_alpha * 100.0);
	app->dock_glass_a_lbl = gtk_label_new(dabuf);
	gtk_widget_add_css_class(app->dock_glass_a_lbl, "di-subtitle");
	gtk_widget_set_size_request(app->dock_glass_a_lbl, 38, -1);
	g_signal_connect(da_scale, "value-changed", G_CALLBACK(on_dock_glass_alpha_changed), app);
	gtk_box_append(GTK_BOX(da_box), da_scale);
	gtk_box_append(GTK_BOX(da_box), app->dock_glass_a_lbl);
	gtk_box_append(GTK_BOX(dk_card),
		make_setting_row(TR("玻璃透明度", "Glass Opacity"), NULL, da_box));

	GtkWidget *db_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *db_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 1.0, 0.02);
	gtk_widget_set_size_request(db_scale, 130, -1);
	gtk_scale_set_draw_value(GTK_SCALE(db_scale), FALSE);
	gtk_range_set_value(GTK_RANGE(db_scale), app->dock_glass_blur);
	char dbbuf[16];
	snprintf(dbbuf, sizeof(dbbuf), "%.0f%%", app->dock_glass_blur * 100.0);
	app->dock_glass_b_lbl = gtk_label_new(dbbuf);
	gtk_widget_add_css_class(app->dock_glass_b_lbl, "di-subtitle");
	gtk_widget_set_size_request(app->dock_glass_b_lbl, 38, -1);
	g_signal_connect(db_scale, "value-changed", G_CALLBACK(on_dock_glass_blur_changed), app);
	gtk_box_append(GTK_BOX(db_box), db_scale);
	gtk_box_append(GTK_BOX(db_box), app->dock_glass_b_lbl);
	gtk_box_append(GTK_BOX(dk_card),
		make_setting_row(TR("玻璃模糊度", "Glass Blur"), NULL, db_box));

	app->dock_pin_cnt_lbl = gtk_label_new("0");
	gtk_widget_add_css_class(app->dock_pin_cnt_lbl, "di-subtitle");
	dock_update_pin_cnt_label(app);
	gtk_box_append(GTK_BOX(dk_card),
		make_setting_row(TR("已固定应用", "Pinned Apps"), NULL, app->dock_pin_cnt_lbl));

	GtkWidget *reset_pins_btn = gtk_button_new_with_label(TR("重置默认固定应用", "Reset Default Pins"));
	gtk_widget_add_css_class(reset_pins_btn, "di-chip");
	g_signal_connect(reset_pins_btn, "clicked", G_CALLBACK(on_dock_reset_pins_clicked), app);
	gtk_box_append(GTK_BOX(dk_card), reset_pins_btn);

	gtk_box_append(GTK_BOX(dk_page), dk_card);
	gtk_stack_add_named(GTK_STACK(stk), dk_page, "dock");

	/* --- Page 3: Upgraded Visual Display Settings (Style 2 preview + presets + Hz slider) --- */
	GtkWidget *dp_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	GtkWidget *dp_hdr = gtk_label_new(TR("显示设置", "Display Settings"));
	gtk_widget_set_halign(dp_hdr, GTK_ALIGN_START);
	gtk_widget_add_css_class(dp_hdr, "di-title");
	gtk_box_append(GTK_BOX(dp_page), dp_hdr);

	GtkWidget *dp_split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
	gtk_widget_set_vexpand(dp_split, TRUE);

	/* Left visual monitor preview */
	app->disp_preview_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(app->disp_preview_area, 188, 148);
	gtk_widget_set_valign(app->disp_preview_area, GTK_ALIGN_CENTER);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->disp_preview_area), on_disp_preview_draw, app, NULL);
	gtk_box_append(GTK_BOX(dp_split), app->disp_preview_area);

	/* Right dynamic 2-column resolution grid (populated from real EDID modes!) */
	GtkWidget *dp_right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_set_hexpand(dp_right, TRUE);
	app->disp_preset_grid = gtk_grid_new();
	gtk_grid_set_row_spacing(GTK_GRID(app->disp_preset_grid), 8);
	gtk_grid_set_column_spacing(GTK_GRID(app->disp_preset_grid), 8);
	gtk_grid_set_column_homogeneous(GTK_GRID(app->disp_preset_grid), TRUE);
	app->disp_built_src_count = -1;

	GtkWidget *p_scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(p_scroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(p_scroll, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(p_scroll), app->disp_preset_grid);
	gtk_box_append(GTK_BOX(dp_right), p_scroll);

	/* Refresh rate slider */
	GtkWidget *hz_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	app->disp_hz_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 60.0, 240.0, 1.0);
	gtk_widget_set_hexpand(app->disp_hz_scale, TRUE);
	gtk_scale_set_draw_value(GTK_SCALE(app->disp_hz_scale), FALSE);
	gtk_range_set_value(GTK_RANGE(app->disp_hz_scale), (app->out_mhz > 0) ? (app->out_mhz / 1000.0) : 60.0);
	g_signal_connect(app->disp_hz_scale, "value-changed", G_CALLBACK(on_disp_hz_scale_changed), app);
	char hzb[16];
	snprintf(hzb, sizeof(hzb), "%d Hz", (app->out_mhz > 0) ? (app->out_mhz / 1000) : 60);
	app->disp_hz_lbl = gtk_label_new(hzb);
	gtk_widget_add_css_class(app->disp_hz_lbl, "disp-preset-dim");
	gtk_widget_set_size_request(app->disp_hz_lbl, 52, -1);
	gtk_box_append(GTK_BOX(hz_row), app->disp_hz_scale);
	gtk_box_append(GTK_BOX(hz_row), app->disp_hz_lbl);
	gtk_box_append(GTK_BOX(dp_right), hz_row);

	/* Hidden-compatible spinbuttons synced with presets & slider */
	app->menu_w_spin = gtk_spin_button_new_with_range(DISP_MIN_W, DISP_MAX_W, 10);
	app->menu_h_spin = gtk_spin_button_new_with_range(DISP_MIN_H, DISP_MAX_H, 10);
	app->menu_hz_spin = gtk_spin_button_new_with_range(DISP_MIN_HZ, DISP_MAX_HZ, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_w_spin), (app->out_w > 0) ? app->out_w : 1920);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_h_spin), (app->out_h > 0) ? app->out_h : 1080);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_hz_spin), (app->out_mhz > 0) ? (app->out_mhz / 1000) : 60);
	gtk_widget_set_visible(app->menu_w_spin, FALSE);
	gtk_widget_set_visible(app->menu_h_spin, FALSE);
	gtk_widget_set_visible(app->menu_hz_spin, FALSE);
	gtk_box_append(GTK_BOX(dp_right), app->menu_w_spin);
	gtk_box_append(GTK_BOX(dp_right), app->menu_h_spin);
	gtk_box_append(GTK_BOX(dp_right), app->menu_hz_spin);

	GtkWidget *apply_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	char cur_buf[128];
	snprintf(cur_buf, sizeof(cur_buf), "%s %d × %d @ %dHz",
		TR("当前：", "Current:"),
		(app->out_w > 0) ? app->out_w : 1920,
		(app->out_h > 0) ? app->out_h : 1200,
		(app->out_mhz > 0) ? (int)lround((double)app->out_mhz / 1000.0) : 60);
	app->disp_cur_lbl = gtk_label_new(cur_buf);
	gtk_widget_add_css_class(app->disp_cur_lbl, "di-subtitle");
	gtk_widget_set_hexpand(app->disp_cur_lbl, TRUE);
	gtk_widget_set_halign(app->disp_cur_lbl, GTK_ALIGN_START);
	GtkWidget *apply_btn = gtk_button_new_with_label(TR("应用", "Apply"));
	gtk_widget_add_css_class(apply_btn, "di-chip");
	gtk_widget_add_css_class(apply_btn, "di-chip-active");
	gtk_widget_set_size_request(apply_btn, 112, 34);
	g_signal_connect(apply_btn, "clicked", G_CALLBACK(on_disp_apply_clicked), app);
	gtk_box_append(GTK_BOX(apply_row), app->disp_cur_lbl);
	gtk_box_append(GTK_BOX(apply_row), apply_btn);
	gtk_box_append(GTK_BOX(dp_right), apply_row);

	gtk_box_append(GTK_BOX(dp_split), dp_right);
	gtk_box_append(GTK_BOX(dp_page), dp_split);
	sync_disp_preset_ui(app);
	gtk_stack_add_named(GTK_STACK(stk), dp_page, "display");

	/* --- Page 4: About This PC --- */
	GtkWidget *ab_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	GtkWidget *ab_hdr = gtk_label_new(TR("关于本机", "About"));
	gtk_widget_set_halign(ab_hdr, GTK_ALIGN_START);
	gtk_widget_add_css_class(ab_hdr, "di-title");
	gtk_box_append(GTK_BOX(ab_page), ab_hdr);

	GtkWidget *ab_hero = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
	gtk_widget_add_css_class(ab_hero, "di-tonal-card");
	GtkWidget *ab_logo = make_vector_icon(app, NULL, NULL, 40, ICON_ARCH);
	gtk_widget_set_valign(ab_logo, GTK_ALIGN_CENTER);
	GtkWidget *ab_htxt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_valign(ab_htxt, GTK_ALIGN_CENTER);
	GtkWidget *ab_name = gtk_label_new("Kasumi Desktop");
	gtk_widget_set_halign(ab_name, GTK_ALIGN_START);
	gtk_widget_add_css_class(ab_name, "di-row-title");
	char os_pretty[128];
	about_read_os_pretty_name(os_pretty, sizeof(os_pretty));
	char os_sub[192];
	snprintf(os_sub, sizeof(os_sub), "%s · Wayland (wlroots)", os_pretty);
	GtkWidget *ab_sub = gtk_label_new(os_sub);
	gtk_widget_set_halign(ab_sub, GTK_ALIGN_START);
	gtk_widget_add_css_class(ab_sub, "di-subtitle");
	gtk_box_append(GTK_BOX(ab_htxt), ab_name);
	gtk_box_append(GTK_BOX(ab_htxt), ab_sub);
	gtk_box_append(GTK_BOX(ab_hero), ab_logo);
	gtk_box_append(GTK_BOX(ab_hero), ab_htxt);
	gtk_box_append(GTK_BOX(ab_page), ab_hero);

	GtkWidget *ab_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(ab_card, "di-tonal-card");
	GtkWidget *v_host = NULL, *v_kernel = NULL, *v_cpu = NULL, *v_mem = NULL, *v_res = NULL, *v_up = NULL;
	gtk_box_append(GTK_BOX(ab_card), make_about_kv_row(TR("主机名", "Host"), &v_host));
	gtk_box_append(GTK_BOX(ab_card), make_about_kv_row(TR("内核版本", "Kernel"), &v_kernel));
	gtk_box_append(GTK_BOX(ab_card), make_about_kv_row(TR("处理器", "CPU"), &v_cpu));
	gtk_box_append(GTK_BOX(ab_card), make_about_kv_row(TR("内存", "Memory"), &v_mem));
	gtk_box_append(GTK_BOX(ab_card), make_about_kv_row(TR("分辨率", "Display"), &v_res));
	gtk_box_append(GTK_BOX(ab_card), make_about_kv_row(TR("运行时间", "Uptime"), &v_up));
	g_object_set_data(G_OBJECT(ab_card), "about-host", v_host);
	g_object_set_data(G_OBJECT(ab_card), "about-kernel", v_kernel);
	g_object_set_data(G_OBJECT(ab_card), "about-cpu", v_cpu);
	g_object_set_data(G_OBJECT(ab_card), "about-mem", v_mem);
	g_object_set_data(G_OBJECT(ab_card), "about-res", v_res);
	g_object_set_data(G_OBJECT(ab_card), "about-uptime", v_up);
	g_object_set_data(G_OBJECT(stk), "about-card", ab_card);
	about_refresh_labels(app, ab_card);
	gtk_box_append(GTK_BOX(ab_page), ab_card);
	gtk_stack_add_named(GTK_STACK(stk), ab_page, "about");

	gtk_stack_set_visible_child_name(GTK_STACK(stk), "appearance");

	gtk_box_append(GTK_BOX(root), nav);
	gtk_box_append(GTK_BOX(root), stk);
	return root;
}

struct draw_pt {
	double x, y;
};

struct draw_stroke {
	GArray *pts;
	double r, g, b;
	double width;
	bool eraser;
};

static void sync_draw_widgets(struct bar_app *app) {
	if (!app->draw_win || !app->draw_card) return;
	if (!app->draw_open && app->draw_tick_id == 0) {
		gtk_widget_set_visible(app->draw_card, FALSE);
		gtk_widget_set_visible(app->draw_win, FALSE);
		update_surface_input_rect(app->draw_win, 0, 0, 0, 0);
		return;
	}
	gtk_widget_set_visible(app->draw_win, TRUE);
	gtk_widget_set_visible(app->draw_card, TRUE);
	int dx = (int)lround(app->draw_x);
	int dy = (int)lround(app->draw_y);
	int dw = (int)lround(app->draw_w);
	int dh = (int)lround(app->draw_h);
	if (dw < 20) dw = 20;
	if (dh < 40) dh = 40;

	tiny_morph_bin_set_bg(app->draw_card, app->m3.surface, 0.96);
	gtk_fixed_move(GTK_FIXED(app->draw_fixed), app->draw_card, (double)dx, (double)dy);
	double rad = 22.0;
	tiny_morph_bin_update(app->draw_card, dw, dh, 420, 300, rad,
		app->draw_open ? 1.0 : clamp_d((double)(dh - 20) / 140.0, 0.0, 1.0));
	if (app->draw_open) {
		update_surface_input_rect(app->draw_win, dx, dy, dw, dh);
	} else {
		update_surface_input_rect(app->draw_win, 0, 0, 0, 0);
	}
}

static gboolean on_draw_tick(GtkWidget *w, GdkFrameClock *clock, gpointer user_data) {
	(void)w;
	struct bar_app *app = user_data;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	gint64 nom_us = bar_nom_dt_us(app);
	gint64 dt_us = (app->draw_last_us > 0) ? (now_us - app->draw_last_us) : nom_us;
	if (dt_us <= 0 || dt_us > nom_us * 3) dt_us = nom_us;
	app->draw_last_us = now_us;
	double dt = (double)dt_us / 1000000.0;

	spring_step(&app->draw_x, &app->draw_vx, app->draw_tx, 340.0, 34.0, dt);
	spring_step(&app->draw_y, &app->draw_vy, app->draw_ty, 340.0, 34.0, dt);
	spring_step(&app->draw_w, &app->draw_vw, app->draw_tw, 340.0, 34.0, dt);
	spring_step(&app->draw_h, &app->draw_vh, app->draw_th, 340.0, 34.0, dt);
	sync_draw_widgets(app);

	bool settled = fabs(app->draw_w - app->draw_tw) < 1.5 &&
		fabs(app->draw_h - app->draw_th) < 1.5 &&
		fabs(app->draw_y - app->draw_ty) < 1.5 &&
		fabs(app->draw_vh) < 8.0 &&
		fabs(app->draw_vw) < 8.0;
	if (settled) {
		app->draw_x = app->draw_tx;
		app->draw_y = app->draw_ty;
		app->draw_w = app->draw_tw;
		app->draw_h = app->draw_th;
		app->draw_vx = app->draw_vy = app->draw_vw = app->draw_vh = 0.0;
		app->draw_last_us = 0;
		app->draw_tick_id = 0;
		sync_draw_widgets(app);
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static const char *SVG_PEN =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<path d='M12 20h9'/><path d='M16.5 3.5a2.1 2.1 0 0 1 3 3L7 19l-4 1 1-4Z'/></svg>";

static const char *SVG_WINDOWS =
	"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
	"stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
	"<rect x='3' y='7' width='13' height='13' rx='2'/>"
	"<path d='M8 7V5a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-2'/></svg>";

static void toggle_draw_pad(struct bar_app *app) {
	int ow = (app->out_w > 0) ? app->out_w : 1280;
	int target_w = 420;
	int target_h = 300;
	double px = clamp_d((double)(ow - target_w - 12), 10.0, (double)ow);
	app->draw_open = !app->draw_open;
	if (app->draw_open) {
		if (app->draw_w < 100.0) {
			app->draw_x = px;
			app->draw_y = 6.0;
			app->draw_w = (double)target_w;
			app->draw_h = 20.0;
		}
		app->draw_tx = px;
		app->draw_ty = 46.0;
		app->draw_tw = (double)target_w;
		app->draw_th = (double)target_h;
		gtk_stack_set_visible_child_name(GTK_STACK(app->draw_stack), "pad");
		if (app->draw_apps_flow) {
			GObject *sub = g_object_get_data(G_OBJECT(app->draw_stack), "sub-stack");
			if (sub && GTK_IS_STACK(sub)) {
				gtk_stack_set_visible_child_name(GTK_STACK(sub), "apps");
			}
		}
	} else {
		app->draw_tx = px;
		app->draw_ty = 6.0;
		app->draw_tw = (double)target_w;
		app->draw_th = 20.0;
		update_surface_input_rect(app->draw_win, 0, 0, 0, 0);
	}
	if (app->draw_open) {
		gtk_widget_set_visible(app->draw_win, TRUE);
		gtk_widget_set_visible(app->draw_card, TRUE);
	}
	tiny_morph_bin_invalidate_cache(app->draw_card, false);
	if (app->draw_tick_id == 0 && app->draw_win) {
		GdkFrameClock *fc = gtk_widget_get_frame_clock(app->draw_win);
		app->draw_last_us = fc ? gdk_frame_clock_get_frame_time(fc) : 0;
		app->draw_tick_id = gtk_widget_add_tick_callback(app->draw_win, on_draw_tick, app, NULL);
	}
}

static void on_draw_tab_drag_begin(GtkGestureDrag *g, double x, double y, gpointer d) {
	struct bar_app *app = d;
	GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
	graphene_point_t pt = GRAPHENE_POINT_INIT((float)x, (float)y), fpt;
	if (app->draw_fixed && gtk_widget_compute_point(w, app->draw_fixed, &pt, &fpt)) {
		app->draw_tab_drag_y0 = (double)fpt.y - app->draw_y;
	} else {
		app->draw_tab_drag_y0 = y;
	}
	app->draw_tab_dragged = false;
	app->draw_tab_dragging = true;
	sync_draw_widgets(app);
	if (app->draw_win) gtk_widget_queue_draw(app->draw_win);
	if (app->dock_drw_fade) gtk_widget_queue_draw(app->dock_drw_fade);
	if (app->dock_drawer_card) {
		if (app->dock_style == 1) {
			static const double glass_rgb[3] = {0.075, 0.105, 0.148};
			double bg_a = app->bar_glass ? 0.80 : 0.64;
			tiny_morph_bin_set_bg(app->dock_drawer_card, glass_rgb,
				(app->dock_drawer_open ? bg_a : bg_a * app->dd_alpha));
		} else {
			tiny_morph_bin_set_bg(app->dock_drawer_card, app->m3.surface,
				app->dock_drawer_open ? 1.0 : app->dd_alpha);
		}
		tiny_morph_bin_invalidate_cache(app->dock_drawer_card, false);
		gtk_widget_queue_draw(app->dock_drawer_card);
	}
}

static void on_draw_tab_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer d) {
	struct bar_app *app = d;
	double sx = 0, sy = 0;
	gtk_gesture_drag_get_start_point(g, &sx, &sy);
	GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
	graphene_point_t pt = GRAPHENE_POINT_INIT((float)(sx + ox), (float)(sy + oy)), fpt;
	if (!app->draw_fixed || !gtk_widget_compute_point(w, app->draw_fixed, &pt, &fpt)) return;
	double ny = (double)fpt.y - app->draw_tab_drag_y0;
	if (!app->draw_tab_dragged && fabs(ny - app->draw_y) > 4.0) {
		app->draw_tab_dragged = true;
		gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_CLAIMED);
	}
	if (!app->draw_tab_dragged) return;
	int oh = (app->out_h > 0) ? (app->out_h - 50) : 670;
	ny = clamp_d(ny, 8.0, (double)oh - app->draw_h - 8.0);
	app->draw_y = app->draw_ty = ny;
	app->draw_anchor_y = ny + app->draw_h * 0.5;
	sync_draw_widgets(app);
}

static void on_draw_tab_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer d) {
	(void)g; (void)ox; (void)oy;
	struct bar_app *app = d;
	app->draw_tab_dragging = false;
	sync_draw_widgets(app);
	if (app->draw_win) gtk_widget_queue_draw(app->draw_win);
	if (app->dock_drw_fade) gtk_widget_queue_draw(app->dock_drw_fade);
	if (app->dock_drawer_card) {
		if (app->dock_style == 1) {
			static const double glass_rgb[3] = {0.075, 0.105, 0.148};
			double bg_a = app->bar_glass ? 0.80 : 0.64;
			tiny_morph_bin_set_bg(app->dock_drawer_card, glass_rgb,
				(app->dock_drawer_open ? bg_a : bg_a * app->dd_alpha));
		} else {
			tiny_morph_bin_set_bg(app->dock_drawer_card, app->m3.surface,
				app->dock_drawer_open ? 1.0 : app->dd_alpha);
		}
		tiny_morph_bin_invalidate_cache(app->dock_drawer_card, false);
		gtk_widget_queue_draw(app->dock_drawer_card);
	}
}

static void on_draw_toggle_clicked(GtkButton *btn, gpointer user_data) {
	(void)btn;
	struct bar_app *app = user_data;
	if (app->draw_tab_dragged) {
		app->draw_tab_dragged = false;
		return;
	}
	toggle_draw_pad(app);
}

static void on_draw_canvas_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer user_data) {
	(void)area;
	struct bar_app *app = user_data;
	cairo_rounded_rect(cr, 0, 0, (double)w, (double)h, 14.0);
	cairo_set_source_rgb(cr, 0.11, 0.12, 0.15);
	cairo_fill(cr);

	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
	for (int gy = 14; gy < h - 8; gy += 16) {
		for (int gx = 14; gx < w - 8; gx += 16) {
			cairo_arc(cr, (double)gx, (double)gy, 1.0, 0, 2.0 * G_PI);
			cairo_fill(cr);
		}
	}

	if (!app->draw_strokes) return;
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	for (guint i = 0; i < app->draw_strokes->len; i++) {
		struct draw_stroke *st = &g_array_index(app->draw_strokes, struct draw_stroke, i);
		if (!st->pts || st->pts->len == 0) continue;
		if (st->eraser) cairo_set_source_rgb(cr, 0.11, 0.12, 0.15);
		else cairo_set_source_rgb(cr, st->r, st->g, st->b);
		cairo_set_line_width(cr, st->width);
		struct draw_pt *p0 = &g_array_index(st->pts, struct draw_pt, 0);
		cairo_move_to(cr, p0->x, p0->y);
		for (guint j = 1; j < st->pts->len; j++) {
			struct draw_pt *pj = &g_array_index(st->pts, struct draw_pt, j);
			cairo_line_to(cr, pj->x, pj->y);
		}
		if (st->pts->len == 1) cairo_line_to(cr, p0->x + 0.1, p0->y + 0.1);
		cairo_stroke(cr);
	}
}

static void on_draw_drag_begin(GtkGestureDrag *g, double x, double y, gpointer user_data) {
	(void)g;
	struct bar_app *app = user_data;
	if (!app->draw_strokes) return;
	struct draw_stroke st = {
		.pts = g_array_new(FALSE, FALSE, sizeof(struct draw_pt)),
		.r = app->draw_color[0], .g = app->draw_color[1], .b = app->draw_color[2],
		.width = app->draw_eraser ? (app->draw_brush_w * 3.0) : app->draw_brush_w,
		.eraser = app->draw_eraser,
	};
	struct draw_pt pt = { x, y };
	g_array_append_val(st.pts, pt);
	g_array_append_val(app->draw_strokes, st);
	app->draw_cur_stroke = (int)app->draw_strokes->len - 1;
	gtk_widget_queue_draw(app->draw_canvas);
}

static void on_draw_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer user_data) {
	(void)g;
	struct bar_app *app = user_data;
	if (!app->draw_strokes || app->draw_cur_stroke < 0 ||
			app->draw_cur_stroke >= (int)app->draw_strokes->len) return;
	struct draw_stroke *st = &g_array_index(app->draw_strokes, struct draw_stroke, app->draw_cur_stroke);
	struct draw_pt *p0 = &g_array_index(st->pts, struct draw_pt, 0);
	struct draw_pt pt = { p0->x + ox, p0->y + oy };
	g_array_append_val(st->pts, pt);
	gtk_widget_queue_draw(app->draw_canvas);
}

static void on_draw_undo(GtkButton *b, gpointer d) {
	(void)b;
	struct bar_app *app = d;
	if (app->draw_strokes && app->draw_strokes->len > 0) {
		guint idx = app->draw_strokes->len - 1;
		struct draw_stroke *st = &g_array_index(app->draw_strokes, struct draw_stroke, idx);
		if (st->pts) g_array_free(st->pts, TRUE);
		g_array_remove_index(app->draw_strokes, idx);
		gtk_widget_queue_draw(app->draw_canvas);
	}
}

static void on_draw_clear(GtkButton *b, gpointer d) {
	(void)b;
	struct bar_app *app = d;
	if (app->draw_strokes) {
		for (guint i = 0; i < app->draw_strokes->len; i++) {
			struct draw_stroke *st = &g_array_index(app->draw_strokes, struct draw_stroke, i);
			if (st->pts) g_array_free(st->pts, TRUE);
		}
		g_array_set_size(app->draw_strokes, 0);
		gtk_widget_queue_draw(app->draw_canvas);
	}
}

static void on_draw_eraser_toggle(GtkButton *b, gpointer d) {
	struct bar_app *app = d;
	app->draw_eraser = !app->draw_eraser;
	if (app->draw_eraser) gtk_widget_add_css_class(GTK_WIDGET(b), "di-chip-active");
	else gtk_widget_remove_css_class(GTK_WIDGET(b), "di-chip-active");
}

static void on_draw_color_pick(GtkButton *b, gpointer d) {
	struct bar_app *app = d;
	int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "cidx"));
	static const double cols[6][3] = {
		{0.82, 0.74, 1.00}, {0.96, 0.62, 0.72}, {0.64, 0.90, 0.78},
		{0.58, 0.87, 0.96}, {0.98, 0.80, 0.52}, {0.95, 0.96, 0.98}
	};
	if (idx >= 0 && idx < 6) {
		app->draw_color[0] = cols[idx][0];
		app->draw_color[1] = cols[idx][1];
		app->draw_color[2] = cols[idx][2];
		app->draw_eraser = false;
		if (app->draw_color_dot) gtk_widget_queue_draw(app->draw_color_dot);
	}
}

static void on_left_tab_switch(GtkButton *b, gpointer d) {
	struct bar_app *app = d;
	GtkWidget *sub = g_object_get_data(G_OBJECT(b), "sub-stack");
	const char *name = g_object_get_data(G_OBJECT(b), "tab-name");
	if (sub && name) {
		gtk_stack_set_visible_child_name(GTK_STACK(sub), name);
		if (app && app->draw_size_lbl) {
			gtk_widget_set_visible(app->draw_size_lbl, strcmp(name, "canvas") == 0);
		}
	}
}

static void draw_hsv_to_rgb(double h, double s, double v, double *r, double *g, double *b) {
	double c = v * s;
	double x = c * (1.0 - fabs(fmod(h / 60.0, 2.0) - 1.0));
	double m = v - c;
	double r1 = 0, g1 = 0, b1 = 0;
	if (h < 60) { r1 = c; g1 = x; }
	else if (h < 120) { r1 = x; g1 = c; }
	else if (h < 180) { g1 = c; b1 = x; }
	else if (h < 240) { g1 = x; b1 = c; }
	else if (h < 300) { r1 = x; b1 = c; }
	else { r1 = c; b1 = x; }
	*r = r1 + m; *g = g1 + m; *b = b1 + m;
}

static void sync_draw_color_from_hsv(struct bar_app *app) {
	draw_hsv_to_rgb(app->draw_hue, app->draw_sat, app->draw_val,
		&app->draw_color[0], &app->draw_color[1], &app->draw_color[2]);
	app->draw_eraser = false;
	if (app->draw_color_dot) gtk_widget_queue_draw(app->draw_color_dot);
	if (app->draw_sv_area) gtk_widget_queue_draw(app->draw_sv_area);
	if (app->draw_hue_area) gtk_widget_queue_draw(app->draw_hue_area);
}

static void on_draw_sv_draw(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
	(void)a;
	struct bar_app *app = d;
	double hr, hg, hb;
	draw_hsv_to_rgb(app->draw_hue, 1.0, 1.0, &hr, &hg, &hb);
	cairo_rounded_rect(cr, 0, 0, (double)w, (double)h, 8.0);
	cairo_clip(cr);

	cairo_pattern_t *pg_h = cairo_pattern_create_linear(0, 0, (double)w, 0);
	cairo_pattern_add_color_stop_rgb(pg_h, 0.0, 1.0, 1.0, 1.0);
	cairo_pattern_add_color_stop_rgb(pg_h, 1.0, hr, hg, hb);
	cairo_set_source(cr, pg_h);
	cairo_paint(cr);
	cairo_pattern_destroy(pg_h);

	cairo_pattern_t *pg_v = cairo_pattern_create_linear(0, 0, 0, (double)h);
	cairo_pattern_add_color_stop_rgba(pg_v, 0.0, 0.0, 0.0, 0.0, 0.0);
	cairo_pattern_add_color_stop_rgba(pg_v, 1.0, 0.0, 0.0, 0.0, 1.0);
	cairo_set_source(cr, pg_v);
	cairo_paint(cr);
	cairo_pattern_destroy(pg_v);

	double cx = app->draw_sat * (double)w;
	double cy = (1.0 - app->draw_val) * (double)h;
	cairo_arc(cr, cx, cy, 5.0, 0, 2.0 * G_PI);
	cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
	cairo_set_line_width(cr, 2.0);
	cairo_stroke(cr);
}

static void on_draw_hue_draw(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
	(void)a;
	struct bar_app *app = d;
	cairo_rounded_rect(cr, 0, 0, (double)w, (double)h, 6.0);
	cairo_clip(cr);
	cairo_pattern_t *pg = cairo_pattern_create_linear(0, 0, 0, (double)h);
	for (int i = 0; i <= 6; i++) {
		double r, g, b;
		draw_hsv_to_rgb((double)i * 60.0, 1.0, 1.0, &r, &g, &b);
		cairo_pattern_add_color_stop_rgb(pg, (double)i / 6.0, r, g, b);
	}
	cairo_set_source(cr, pg);
	cairo_paint(cr);
	cairo_pattern_destroy(pg);

	double hy = (app->draw_hue / 360.0) * (double)h;
	cairo_rectangle(cr, 0, hy - 2.0, (double)w, 4.0);
	cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
	cairo_fill(cr);
}

static void on_draw_sv_drag(GtkGestureDrag *g, double ox, double oy, gpointer d) {
	struct bar_app *app = d;
	double sx, sy;
	gtk_gesture_drag_get_start_point(g, &sx, &sy);
	int w = gtk_widget_get_width(app->draw_sv_area);
	int h = gtk_widget_get_height(app->draw_sv_area);
	if (w > 1 && h > 1) {
		app->draw_sat = clamp_d((sx + ox) / (double)w, 0.0, 1.0);
		app->draw_val = clamp_d(1.0 - (sy + oy) / (double)h, 0.0, 1.0);
		sync_draw_color_from_hsv(app);
	}
}

static void on_draw_sv_begin(GtkGestureDrag *g, double x, double y, gpointer d) {
	(void)g;
	struct bar_app *app = d;
	int w = gtk_widget_get_width(app->draw_sv_area);
	int h = gtk_widget_get_height(app->draw_sv_area);
	if (w > 1 && h > 1) {
		app->draw_sat = clamp_d(x / (double)w, 0.0, 1.0);
		app->draw_val = clamp_d(1.0 - y / (double)h, 0.0, 1.0);
		sync_draw_color_from_hsv(app);
	}
}

static void on_draw_hue_drag(GtkGestureDrag *g, double ox, double oy, gpointer d) {
	(void)ox;
	struct bar_app *app = d;
	double sx, sy;
	gtk_gesture_drag_get_start_point(g, &sx, &sy);
	int h = gtk_widget_get_height(app->draw_hue_area);
	if (h > 1) {
		app->draw_hue = clamp_d((sy + oy) / (double)h, 0.0, 0.999) * 360.0;
		sync_draw_color_from_hsv(app);
	}
}

static void on_draw_hue_begin(GtkGestureDrag *g, double x, double y, gpointer d) {
	(void)g; (void)x;
	struct bar_app *app = d;
	int h = gtk_widget_get_height(app->draw_hue_area);
	if (h > 1) {
		app->draw_hue = clamp_d(y / (double)h, 0.0, 0.999) * 360.0;
		sync_draw_color_from_hsv(app);
	}
}

static void on_draw_color_dot_draw(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
	(void)a;
	struct bar_app *app = d;
	double r = fmin((double)w, (double)h) * 0.42;
	cairo_arc(cr, (double)w * 0.5, (double)h * 0.5, r, 0, 2.0 * G_PI);
	cairo_set_source_rgb(cr, app->draw_color[0], app->draw_color[1], app->draw_color[2]);
	cairo_fill_preserve(cr);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.7);
	cairo_set_line_width(cr, 1.4);
	cairo_stroke(cr);
}

static void on_draw_toggle_size_pop(GtkButton *b, gpointer d) {
	(void)b;
	struct bar_app *app = d;
	bool v = !gtk_widget_get_visible(app->draw_size_pop);
	gtk_widget_set_visible(app->draw_size_pop, v);
	if (v) gtk_widget_set_visible(app->draw_color_pop, FALSE);
}

static void on_draw_toggle_color_pop(GtkButton *b, gpointer d) {
	(void)b;
	struct bar_app *app = d;
	bool v = !gtk_widget_get_visible(app->draw_color_pop);
	gtk_widget_set_visible(app->draw_color_pop, v);
	if (v) gtk_widget_set_visible(app->draw_size_pop, FALSE);
}

static void on_draw_scale_changed(GtkRange *r, gpointer d) {
	struct bar_app *app = d;
	app->draw_brush_w = gtk_range_get_value(r);
	if (app->draw_size_lbl) {
		char sb[16];
		snprintf(sb, sizeof(sb), "%.0fpx", app->draw_brush_w);
		gtk_label_set_text(GTK_LABEL(app->draw_size_lbl), sb);
	}
}

static void on_draw_swatch_draw(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
	(void)d;
	int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(a), "cidx"));
	static const double cols[6][3] = {
		{0.82, 0.74, 1.00}, {0.96, 0.62, 0.72}, {0.64, 0.90, 0.78},
		{0.58, 0.87, 0.96}, {0.98, 0.80, 0.52}, {0.95, 0.96, 0.98}
	};
	if (idx < 0 || idx >= 6) idx = 0;
	double r = fmin((double)w, (double)h) * 0.38;
	cairo_arc(cr, (double)w * 0.5, (double)h * 0.5, r, 0, 2.0 * G_PI);
	cairo_set_source_rgb(cr, cols[idx][0], cols[idx][1], cols[idx][2]);
	cairo_fill(cr);
}

static GtkWidget *build_draw_card(struct bar_app *app) {
	app->draw_strokes = g_array_new(FALSE, FALSE, sizeof(struct draw_stroke));
	app->draw_hue = 265.0; app->draw_sat = 0.26; app->draw_val = 1.0;
	app->draw_color[0] = 0.82; app->draw_color[1] = 0.74; app->draw_color[2] = 1.00;
	app->draw_brush_w = 3.0;
	app->draw_cur_stroke = -1;

	app->draw_stack = gtk_stack_new();
	gtk_stack_set_hhomogeneous(GTK_STACK(app->draw_stack), FALSE);
	gtk_stack_set_vhomogeneous(GTK_STACK(app->draw_stack), FALSE);

	GtkWidget *tab_btn = gtk_button_new_with_label("›");
	gtk_widget_add_css_class(tab_btn, "di-icon-btn");
	g_signal_connect(tab_btn, "clicked", G_CALLBACK(on_draw_toggle_clicked), app);
	GtkGesture *tab_dg = gtk_gesture_drag_new();
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(tab_dg), GTK_PHASE_CAPTURE);
	g_signal_connect(tab_dg, "drag-begin", G_CALLBACK(on_draw_tab_drag_begin), app);
	g_signal_connect(tab_dg, "drag-update", G_CALLBACK(on_draw_tab_drag_update), app);
	g_signal_connect(tab_dg, "drag-end", G_CALLBACK(on_draw_tab_drag_end), app);
	gtk_widget_add_controller(tab_btn, GTK_EVENT_CONTROLLER(tab_dg));
	gtk_stack_add_named(GTK_STACK(app->draw_stack), tab_btn, "tab");

	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_add_css_class(outer, "di-page");

	GtkWidget *sub_stack = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(sub_stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(sub_stack), 150);
	gtk_widget_set_vexpand(sub_stack, TRUE);
	g_object_set_data(G_OBJECT(app->draw_stack), "sub-stack", sub_stack);

	GtkWidget *top_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *col_btn = gtk_button_new_with_label("‹");
	gtk_widget_add_css_class(col_btn, "di-icon-btn");
	g_signal_connect(col_btn, "clicked", G_CALLBACK(on_draw_toggle_clicked), app);

	GtkWidget *t_draw = gtk_button_new();
	gtk_widget_add_css_class(t_draw, "di-icon-btn");
	gtk_button_set_child(GTK_BUTTON(t_draw), make_vector_icon(app, NULL, SVG_PEN, 15, ICON_ON_SURFACE));
	g_object_set_data(G_OBJECT(t_draw), "sub-stack", sub_stack);
	g_object_set_data(G_OBJECT(t_draw), "tab-name", "canvas");
	g_signal_connect(t_draw, "clicked", G_CALLBACK(on_left_tab_switch), app);

	GtkWidget *t_ctrl = gtk_button_new();
	gtk_widget_add_css_class(t_ctrl, "di-icon-btn");
	gtk_button_set_child(GTK_BUTTON(t_ctrl), make_vector_icon(app, NULL, SVG_APPS, 15, ICON_ON_SURFACE));
	g_object_set_data(G_OBJECT(t_ctrl), "sub-stack", sub_stack);
	g_object_set_data(G_OBJECT(t_ctrl), "tab-name", "control");
	g_signal_connect(t_ctrl, "clicked", G_CALLBACK(on_left_tab_switch), app);

	GtkWidget *t_wins = gtk_button_new();
	gtk_widget_add_css_class(t_wins, "di-icon-btn");
	gtk_button_set_child(GTK_BUTTON(t_wins), make_vector_icon(app, NULL, SVG_WINDOWS, 15, ICON_ON_SURFACE));
	g_object_set_data(G_OBJECT(t_wins), "sub-stack", sub_stack);
	g_object_set_data(G_OBJECT(t_wins), "tab-name", "apps");
	g_signal_connect(t_wins, "clicked", G_CALLBACK(on_left_tab_switch), app);

	GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_hexpand(sp, TRUE);
	app->draw_size_lbl = gtk_label_new("3px");
	gtk_widget_add_css_class(app->draw_size_lbl, "di-subtitle");

	GtkWidget *wm_title = gtk_label_new(TR("运行中的窗口", "Open Windows"));
	gtk_widget_set_hexpand(wm_title, TRUE);
	gtk_widget_set_halign(wm_title, GTK_ALIGN_START);
	gtk_widget_set_margin_start(wm_title, 4);
	gtk_widget_add_css_class(wm_title, "di-title");
	GtkWidget *wm_close = gtk_button_new_with_label("×");
	gtk_widget_add_css_class(wm_close, "di-icon-btn");
	g_signal_connect(wm_close, "clicked", G_CALLBACK(on_draw_toggle_clicked), app);

	gtk_widget_set_visible(app->draw_size_lbl, FALSE);
	gtk_widget_set_visible(t_wins, FALSE);
	gtk_widget_set_visible(t_ctrl, FALSE);
	gtk_widget_set_visible(t_draw, FALSE);
	gtk_widget_set_visible(col_btn, FALSE);
	gtk_box_append(GTK_BOX(top_bar), wm_title);
	gtk_box_append(GTK_BOX(top_bar), wm_close);
	gtk_box_append(GTK_BOX(top_bar), col_btn);
	gtk_box_append(GTK_BOX(top_bar), t_wins);
	gtk_box_append(GTK_BOX(top_bar), t_ctrl);
	gtk_box_append(GTK_BOX(top_bar), t_draw);
	gtk_box_append(GTK_BOX(top_bar), sp);
	gtk_box_append(GTK_BOX(top_bar), app->draw_size_lbl);

	GtkGesture *top_dg = gtk_gesture_drag_new();
	g_signal_connect(top_dg, "drag-begin", G_CALLBACK(on_draw_tab_drag_begin), app);
	g_signal_connect(top_dg, "drag-update", G_CALLBACK(on_draw_tab_drag_update), app);
	g_signal_connect(top_dg, "drag-end", G_CALLBACK(on_draw_tab_drag_end), app);
	gtk_widget_add_controller(top_bar, GTK_EVENT_CONTROLLER(top_dg));

	GtkWidget *cov = gtk_overlay_new();
	gtk_widget_set_hexpand(cov, TRUE);
	gtk_widget_set_vexpand(cov, TRUE);

	app->draw_canvas = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->draw_canvas, TRUE);
	gtk_widget_set_vexpand(app->draw_canvas, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->draw_canvas),
		on_draw_canvas_draw, app, NULL);
	GtkGesture *dg = gtk_gesture_drag_new();
	g_signal_connect(dg, "drag-begin", G_CALLBACK(on_draw_drag_begin), app);
	g_signal_connect(dg, "drag-update", G_CALLBACK(on_draw_drag_update), app);
	gtk_widget_add_controller(app->draw_canvas, GTK_EVENT_CONTROLLER(dg));
	gtk_overlay_set_child(GTK_OVERLAY(cov), app->draw_canvas);

	app->draw_color_pop = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_add_css_class(app->draw_color_pop, "di-tonal-card");
	gtk_widget_set_halign(app->draw_color_pop, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(app->draw_color_pop, GTK_ALIGN_END);
	gtk_widget_set_margin_bottom(app->draw_color_pop, 54);
	gtk_widget_set_visible(app->draw_color_pop, FALSE);

	GtkWidget *cp_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	app->draw_sv_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(app->draw_sv_area, 150, 120);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->draw_sv_area), on_draw_sv_draw, app, NULL);
	GtkGesture *svg = gtk_gesture_drag_new();
	g_signal_connect(svg, "drag-begin", G_CALLBACK(on_draw_sv_begin), app);
	g_signal_connect(svg, "drag-update", G_CALLBACK(on_draw_sv_drag), app);
	gtk_widget_add_controller(app->draw_sv_area, GTK_EVENT_CONTROLLER(svg));

	app->draw_hue_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(app->draw_hue_area, 18, 120);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->draw_hue_area), on_draw_hue_draw, app, NULL);
	GtkGesture *hg = gtk_gesture_drag_new();
	g_signal_connect(hg, "drag-begin", G_CALLBACK(on_draw_hue_begin), app);
	g_signal_connect(hg, "drag-update", G_CALLBACK(on_draw_hue_drag), app);
	gtk_widget_add_controller(app->draw_hue_area, GTK_EVENT_CONTROLLER(hg));

	gtk_box_append(GTK_BOX(cp_top), app->draw_sv_area);
	gtk_box_append(GTK_BOX(cp_top), app->draw_hue_area);
	gtk_box_append(GTK_BOX(app->draw_color_pop), cp_top);

	GtkWidget *sw_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	for (int i = 0; i < 6; i++) {
		GtkWidget *cb = gtk_button_new();
		gtk_widget_add_css_class(cb, "di-icon-btn");
		GtkWidget *sw_dot = gtk_drawing_area_new();
		gtk_widget_set_size_request(sw_dot, 20, 20);
		g_object_set_data(G_OBJECT(sw_dot), "cidx", GINT_TO_POINTER(i));
		gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(sw_dot), on_draw_swatch_draw, NULL, NULL);
		gtk_button_set_child(GTK_BUTTON(cb), sw_dot);
		g_object_set_data(G_OBJECT(cb), "cidx", GINT_TO_POINTER(i));
		g_signal_connect(cb, "clicked", G_CALLBACK(on_draw_color_pick), app);
		gtk_box_append(GTK_BOX(sw_row), cb);
	}
	gtk_box_append(GTK_BOX(app->draw_color_pop), sw_row);
	gtk_overlay_add_overlay(GTK_OVERLAY(cov), app->draw_color_pop);

	app->draw_size_pop = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_add_css_class(app->draw_size_pop, "di-tonal-card");
	gtk_widget_set_halign(app->draw_size_pop, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(app->draw_size_pop, GTK_ALIGN_END);
	gtk_widget_set_margin_bottom(app->draw_size_pop, 54);
	gtk_widget_set_visible(app->draw_size_pop, FALSE);
	GtkWidget *sc = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 1.0, 20.0, 1.0);
	gtk_widget_set_size_request(sc, 160, -1);
	gtk_range_set_value(GTK_RANGE(sc), 3.0);
	gtk_scale_set_draw_value(GTK_SCALE(sc), FALSE);
	g_signal_connect(sc, "value-changed", G_CALLBACK(on_draw_scale_changed), app);
	gtk_box_append(GTK_BOX(app->draw_size_pop),
		make_vector_icon(app, NULL, SVG_PEN, 14, ICON_ON_SURFACE));
	gtk_box_append(GTK_BOX(app->draw_size_pop), sc);
	gtk_overlay_add_overlay(GTK_OVERLAY(cov), app->draw_size_pop);

	GtkWidget *tools = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(tools, "di-tonal-card");
	gtk_widget_set_halign(tools, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(tools, GTK_ALIGN_END);
	gtk_widget_set_margin_bottom(tools, 10);

	GtkWidget *undo_b = gtk_button_new_with_label("↶");
	gtk_widget_add_css_class(undo_b, "di-icon-btn");
	g_signal_connect(undo_b, "clicked", G_CALLBACK(on_draw_undo), app);
	GtkWidget *sz_b = gtk_button_new();
	gtk_widget_add_css_class(sz_b, "di-icon-btn");
	gtk_button_set_child(GTK_BUTTON(sz_b), make_vector_icon(app, NULL, SVG_PEN, 15, ICON_ON_SURFACE));
	g_signal_connect(sz_b, "clicked", G_CALLBACK(on_draw_toggle_size_pop), app);
	GtkWidget *era_b = gtk_button_new_with_label("⌫");
	gtk_widget_add_css_class(era_b, "di-icon-btn");
	g_signal_connect(era_b, "clicked", G_CALLBACK(on_draw_eraser_toggle), app);
	GtkWidget *col_pop_b = gtk_button_new();
	gtk_widget_add_css_class(col_pop_b, "di-icon-btn");
	app->draw_color_dot = gtk_drawing_area_new();
	gtk_widget_set_size_request(app->draw_color_dot, 22, 22);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->draw_color_dot),
		on_draw_color_dot_draw, app, NULL);
	gtk_button_set_child(GTK_BUTTON(col_pop_b), app->draw_color_dot);
	g_signal_connect(col_pop_b, "clicked", G_CALLBACK(on_draw_toggle_color_pop), app);
	GtkWidget *clr_b = gtk_button_new_with_label("✕");
	gtk_widget_add_css_class(clr_b, "di-icon-btn");
	g_signal_connect(clr_b, "clicked", G_CALLBACK(on_draw_clear), app);

	gtk_box_append(GTK_BOX(tools), undo_b);
	gtk_box_append(GTK_BOX(tools), sz_b);
	gtk_box_append(GTK_BOX(tools), era_b);
	gtk_box_append(GTK_BOX(tools), col_pop_b);
	gtk_box_append(GTK_BOX(tools), clr_b);
	gtk_overlay_add_overlay(GTK_OVERLAY(cov), tools);

	GtkWidget *legacy_flow = gtk_flow_box_new();
	gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(legacy_flow), 6);
	gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(legacy_flow), GTK_SELECTION_NONE);
	gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(legacy_flow), 10);
	gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(legacy_flow), 10);
	gtk_widget_set_halign(legacy_flow, GTK_ALIGN_START);
	gtk_widget_set_valign(legacy_flow, GTK_ALIGN_START);

	GtkWidget *apps_scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(apps_scroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_hexpand(apps_scroll, TRUE);
	gtk_widget_set_vexpand(apps_scroll, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(apps_scroll), legacy_flow);

	gtk_stack_add_named(GTK_STACK(sub_stack), apps_scroll, "apps");
	gtk_stack_add_named(GTK_STACK(sub_stack), cov, "canvas");
	gtk_stack_set_visible_child_name(GTK_STACK(sub_stack), "apps");

	g_free(app->last_wins_sig);
	app->last_wins_sig = NULL;
	rebuild_running_pills(app);

	gtk_box_append(GTK_BOX(outer), top_bar);
	gtk_box_append(GTK_BOX(outer), sub_stack);
	gtk_stack_add_named(GTK_STACK(app->draw_stack), outer, "pad");
	gtk_stack_set_visible_child_name(GTK_STACK(app->draw_stack), "tab");

	return tiny_morph_bin_new(app->draw_stack);
}

static GtkWidget *make_w11_row(struct bar_app *app, const char *svg,
		const char *label_txt, bool has_chevron, GCallback cb) {
	GtkWidget *btn = gtk_button_new();
	gtk_widget_add_css_class(btn, "w11-item");
	gtk_widget_set_focus_on_click(btn, FALSE);
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	GtkWidget *ico = make_vector_icon(app, NULL, svg, 15, ICON_ON_SURFACE);
	GtkWidget *lbl = gtk_label_new(label_txt);
	gtk_widget_set_hexpand(lbl, TRUE);
	gtk_widget_set_halign(lbl, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(row), ico);
	gtk_box_append(GTK_BOX(row), lbl);
	if (has_chevron) {
		GtkWidget *chev = make_vector_icon(app, NULL, SVG_CHEVRON_R, 14, ICON_ON_SURFACE_VAR);
		gtk_box_append(GTK_BOX(row), chev);
	}
	gtk_button_set_child(GTK_BUTTON(btn), row);
	g_signal_connect(btn, "clicked", cb, app);
	return btn;
}

static GtkWidget *make_w11_sep(void) {
	GtkWidget *sep = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(sep, "w11-sep");
	return sep;
}

static GtkWidget *build_desktop_menu_card(struct bar_app *app) {
	app->menu_stack = gtk_stack_new();
	gtk_stack_set_hhomogeneous(GTK_STACK(app->menu_stack), FALSE);
	gtk_stack_set_vhomogeneous(GTK_STACK(app->menu_stack), FALSE);
	gtk_stack_set_transition_type(GTK_STACK(app->menu_stack),
		GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
	gtk_stack_set_transition_duration(GTK_STACK(app->menu_stack), 100);

	/* Main Win11-style streamlined context list */
	GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_add_css_class(main_box, "w11-menu-box");
	gtk_box_append(GTK_BOX(main_box), make_w11_row(app, SVG_DISPLAY, TR("显示设置", "Display"), true,
		G_CALLBACK(on_w11_display_sub_clicked)));
	gtk_box_append(GTK_BOX(main_box), make_w11_row(app, SVG_WALLPAPER, TR("更换壁纸", "Wallpaper"), false,
		G_CALLBACK(on_w11_wallpaper_clicked)));
	gtk_box_append(GTK_BOX(main_box), make_w11_sep());
	gtk_box_append(GTK_BOX(main_box), make_w11_row(app, SVG_FOLDER, TR("文件管理", "Files"), false,
		G_CALLBACK(on_w11_files_clicked)));
	gtk_box_append(GTK_BOX(main_box), make_w11_row(app, SVG_TERMINAL, TR("终端", "Terminal"), false,
		G_CALLBACK(on_w11_terminal_clicked)));
	gtk_box_append(GTK_BOX(main_box), make_w11_row(app, SVG_APPS, TR("应用列表", "Apps"), false,
		G_CALLBACK(on_w11_apps_clicked)));

	/* Display Settings Drilldown Subpage (Symbol-only Compact Controls) */
	GtkWidget *disp_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_add_css_class(disp_box, "w11-menu-box");
	GtkWidget *dhdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *back = gtk_button_new();
	gtk_widget_add_css_class(back, "di-icon-btn");
	gtk_button_set_child(GTK_BUTTON(back),
		make_vector_icon(app, NULL, SVG_CHEVRON_L, 14, ICON_ON_SURFACE));
	g_signal_connect(back, "clicked", G_CALLBACK(on_w11_display_back_clicked), app);
	GtkWidget *d_ico = make_vector_icon(app, NULL, SVG_DISPLAY, 16, ICON_ON_SURFACE);
	GtkWidget *dsp_spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_hexpand(dsp_spacer, TRUE);
	app->menu_out_badge = gtk_label_new("1280×720");
	gtk_widget_add_css_class(app->menu_out_badge, "di-subtitle");
	gtk_box_append(GTK_BOX(dhdr), back);
	gtk_box_append(GTK_BOX(dhdr), d_ico);
	gtk_box_append(GTK_BOX(dhdr), dsp_spacer);
	gtk_box_append(GTK_BOX(dhdr), app->menu_out_badge);

	GtkWidget *res_card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(res_card, "di-tonal-card");
	gtk_widget_set_valign(res_card, GTK_ALIGN_CENTER);
	GtkWidget *res_ico = make_vector_icon(app, NULL, SVG_DISPLAY, 15, ICON_ON_SURFACE_VAR);
	GtkWidget *legacy_w = gtk_spin_button_new_with_range(DISP_MIN_W, DISP_MAX_W, 10);
	gtk_spin_button_set_increments(GTK_SPIN_BUTTON(legacy_w), 10, 100);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(legacy_w), TRUE);
	gtk_editable_set_width_chars(GTK_EDITABLE(legacy_w), 4);
	gtk_widget_add_css_class(legacy_w, "di-spin");
	gtk_widget_set_hexpand(legacy_w, TRUE);
	g_signal_connect(legacy_w, "activate", G_CALLBACK(on_disp_spin_activate), app);

	GtkWidget *xsep = gtk_label_new("×");
	gtk_widget_add_css_class(xsep, "di-subtitle");

	GtkWidget *legacy_h = gtk_spin_button_new_with_range(DISP_MIN_H, DISP_MAX_H, 10);
	gtk_spin_button_set_increments(GTK_SPIN_BUTTON(legacy_h), 10, 100);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(legacy_h), TRUE);
	gtk_editable_set_width_chars(GTK_EDITABLE(legacy_h), 4);
	gtk_widget_add_css_class(legacy_h, "di-spin");
	gtk_widget_set_hexpand(legacy_h, TRUE);
	g_signal_connect(legacy_h, "activate", G_CALLBACK(on_disp_spin_activate), app);

	gtk_box_append(GTK_BOX(res_card), res_ico);
	gtk_box_append(GTK_BOX(res_card), legacy_w);
	gtk_box_append(GTK_BOX(res_card), xsep);
	gtk_box_append(GTK_BOX(res_card), legacy_h);

	GtkWidget *hz_card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_add_css_class(hz_card, "di-tonal-card");
	gtk_widget_set_valign(hz_card, GTK_ALIGN_CENTER);
	GtkWidget *hz_ico = make_vector_icon(app, NULL, SVG_REFRESH, 15, ICON_ON_SURFACE_VAR);
	GtkWidget *legacy_hz = gtk_spin_button_new_with_range(DISP_MIN_HZ, DISP_MAX_HZ, 1);
	gtk_spin_button_set_increments(GTK_SPIN_BUTTON(legacy_hz), 1, 15);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(legacy_hz), TRUE);
	gtk_editable_set_width_chars(GTK_EDITABLE(legacy_hz), 3);
	gtk_widget_add_css_class(legacy_hz, "di-spin");
	gtk_widget_set_hexpand(legacy_hz, TRUE);
	g_signal_connect(legacy_hz, "activate",
		G_CALLBACK(on_disp_spin_activate), app);

	gtk_box_append(GTK_BOX(hz_card), hz_ico);
	gtk_box_append(GTK_BOX(hz_card), legacy_hz);

	GtkWidget *action_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *theme_seg = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_add_css_class(theme_seg, "di-seg-wrap");

	app->menu_moon_btn = gtk_button_new();
	gtk_widget_add_css_class(app->menu_moon_btn, "di-chip");
	gtk_widget_add_css_class(app->menu_moon_btn, "di-theme-btn");
	gtk_widget_add_css_class(app->menu_moon_btn, "di-chip-active");
	app->menu_moon_img = make_vector_icon(app, NULL, NULL, 16, ICON_MOON);
	gtk_button_set_child(GTK_BUTTON(app->menu_moon_btn), app->menu_moon_img);
	g_signal_connect(app->menu_moon_btn, "clicked", G_CALLBACK(on_theme_moon_clicked), app);

	app->menu_sun_btn = gtk_button_new();
	gtk_widget_add_css_class(app->menu_sun_btn, "di-chip");
	gtk_widget_add_css_class(app->menu_sun_btn, "di-theme-btn");
	app->menu_sun_img = make_vector_icon(app, NULL, NULL, 16, ICON_SUN);
	gtk_button_set_child(GTK_BUTTON(app->menu_sun_btn), app->menu_sun_img);
	g_signal_connect(app->menu_sun_btn, "clicked", G_CALLBACK(on_theme_sun_clicked), app);

	gtk_box_append(GTK_BOX(theme_seg), app->menu_moon_btn);
	gtk_box_append(GTK_BOX(theme_seg), app->menu_sun_btn);

	GtkWidget *apply_btn = gtk_button_new();
	gtk_widget_add_css_class(apply_btn, "di-chip");
	gtk_widget_add_css_class(apply_btn, "di-chip-active");
	gtk_widget_set_hexpand(apply_btn, TRUE);
	gtk_button_set_child(GTK_BUTTON(apply_btn),
		make_vector_icon(app, NULL, SVG_CHECK, 16, ICON_ON_PRIMARY));
	g_signal_connect(apply_btn, "clicked", G_CALLBACK(on_disp_apply_clicked), app);

	gtk_box_append(GTK_BOX(action_row), theme_seg);
	gtk_box_append(GTK_BOX(action_row), apply_btn);

	gtk_box_append(GTK_BOX(disp_box), dhdr);
	gtk_box_append(GTK_BOX(disp_box), res_card);
	gtk_box_append(GTK_BOX(disp_box), hz_card);
	gtk_box_append(GTK_BOX(disp_box), action_row);

	gtk_stack_add_named(GTK_STACK(app->menu_stack), main_box, "main");
	gtk_stack_add_named(GTK_STACK(app->menu_stack), disp_box, "display");

	return tiny_morph_bin_new(app->menu_stack);
}

static void position_hotkeys_card(struct bar_app *app) {
	if (!app->hotkeys_fixed || !app->hotkeys_card) return;
	int ow = (app->out_w > 0) ? app->out_w : 1280;
	int oh = (app->out_h > 50) ? (app->out_h - 50) : 670;
	int nat_w = 540, nat_h = 540, min_w = 0, min_h = 0;
	gtk_widget_measure(app->hotkeys_card, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	if (nat_w < 540) nat_w = 540;
	gtk_widget_measure(app->hotkeys_card, GTK_ORIENTATION_VERTICAL, nat_w, &min_h, &nat_h, NULL, NULL);
	int x = (ow - nat_w) / 2;
	int y = (oh - nat_h) / 2;
	if (x < 12) x = 12;
	if (y < 12) y = 12;
	gtk_fixed_move(GTK_FIXED(app->hotkeys_fixed), app->hotkeys_card, (double)x, (double)y);
}

static void show_hotkeys_modal(struct bar_app *app, bool show) {
	if (!app->hotkeys_win) return;
	app->hotkeys_open = show;
	if (show) {
		position_hotkeys_card(app);
		gtk_widget_set_visible(app->hotkeys_win, TRUE);
		gtk_window_present(GTK_WINDOW(app->hotkeys_win));
	} else {
		gtk_widget_set_visible(app->hotkeys_win, FALSE);
	}
}

void toggle_hotkeys_modal(struct bar_app *app) {
	show_hotkeys_modal(app, !app->hotkeys_open);
}

static void on_hotkeys_bg_pressed(GtkGestureClick *g, int n_press, double x, double y, gpointer d) {
	(void)g; (void)n_press;
	struct bar_app *app = d;
	if (!app->hotkeys_card || !app->hotkeys_win) return;
	graphene_rect_t bounds;
	if (gtk_widget_compute_bounds(app->hotkeys_card, app->hotkeys_win, &bounds)) {
		graphene_point_t pt = GRAPHENE_POINT_INIT((float)x, (float)y);
		if (!graphene_rect_contains_point(&bounds, &pt)) {
			show_hotkeys_modal(app, false);
		}
	} else {
		show_hotkeys_modal(app, false);
	}
}

static gboolean on_hotkeys_key_pressed(GtkEventControllerKey *c, guint keyval,
		guint keycode, GdkModifierType state, gpointer d) {
	(void)c; (void)keycode; (void)state;
	struct bar_app *app = d;
	if (keyval == GDK_KEY_Escape || keyval == GDK_KEY_Return) {
		show_hotkeys_modal(app, false);
		return TRUE;
	}
	return FALSE;
}

static gboolean show_hotkeys_startup_cb(gpointer d) {
	struct bar_app *app = d;
	show_hotkeys_modal(app, true);
	return G_SOURCE_REMOVE;
}

static GtkWidget *build_hotkeys_card(struct bar_app *app) {
	(void)app;
	GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
	gtk_widget_add_css_class(card, "hk-card");
	gtk_widget_set_size_request(card, 540, -1);

	GtkWidget *title = gtk_label_new(TR("常用快捷键", "Important Hotkeys"));
	gtk_widget_add_css_class(title, "hk-title");
	gtk_widget_set_halign(title, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(card), title);

	static const struct {
		const char *key_zh;
		const char *key_en;
		const char *zh;
		const char *en;
	} rows[] = {
		{ "Super + Shift + /", "Super + Shift + /", "显示 / 隐藏快捷键提示", "Show Important Hotkeys" },
		{ "Super + Shift + E", "Super + Shift + E", "退出 Kasumi", "Exit Kasumi" },
		{ "Super + Q", "Super + Q", "关闭当前聚焦窗口", "Close Focused Window" },
		{ "Super + ← / → / ↑ / ↓", "Super + ← / → / ↑ / ↓", "按方向切换聚焦窗口（2D 空间导航）", "Focus Window in Direction (2D)" },
		{ "Super + Shift + 方向键", "Super + Shift + Arrows", "左右移列 / 同列上下调整顺序", "Move Column / Reorder in Stack" },
		{ "Super + [ / ]", "Super + [ / ]", "并入左/右侧列堆叠或拆出独立列", "Consume / Expel Window Column" },
		{ "Super + 鼠标左键拖动", "Super + Left Drag", "拖拽窗口合并堆叠 / 拆列（蓝框预览）", "Drag Window to Stack / Split" },
		{ "Super + T", "Super + T", "在右侧新开终端", "Open a Terminal" },
		{ "Super + Shift + T", "Super + Shift + T", "在当前窗口内拆分打开终端", "Split & Open Terminal in Place" },
		{ "Super + S / Shift + S", "Super + S / Shift + S", "切换横纵分屏 / 自动嵌套分屏开关", "Toggle Split Dir / Auto Grid Split" },
		{ "Super + Shift + - / +", "Super + Shift + - / +", "调整当前分屏比例", "Adjust Split Ratio" },
		{ "Super + W", "Super + W", "百叶窗展开 / 恢复窗口排列", "Toggle Side Window Stack" },
		{ "Super + 1 .. 9", "Super + 1 .. 9", "切换工作区", "Switch Workspace" },
		{ "Super + Shift + 1 .. 9", "Super + Shift + 1 .. 9", "移动窗口到指定工作区", "Move Window to Workspace" },
		{ "Super + R / Shift + R", "Super + R / Shift + R", "切换预设列宽 / 弹出独立列", "Cycle Preset Width / Reset Column" },
		{ "Super + - / +", "Super + - / +", "微调列宽", "Adjust Column Width" },
		{ "Super + F / Shift + F", "Super + F / Shift + F", "最大化列 / 全屏切换", "Maximize Column / Fullscreen" },
		{ "Super + V", "Super + V", "切换浮动 / 平铺模式", "Toggle Floating / Tiling" },
		{ "Super + C", "Super + C", "居中当前列", "Center Column" },
		{ "Super + O / Tab", "Super + O / Tab", "打开工作区总览", "Open the Overview" },
		{ "PrtScr", "PrtScr", "屏幕截图", "Take a Screenshot" },
		{ "Super + D", "Super + D", "打开应用启动器", "Run an Application" },
		{ "Super + L", "Super + L", "锁定屏幕", "Lock the Screen" },
	};

	for (size_t i = 0; i < G_N_ELEMENTS(rows); i++) {
		GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
		GtkWidget *klbl = gtk_label_new(TR(rows[i].key_zh, rows[i].key_en));
		gtk_widget_add_css_class(klbl, "hk-key");
		gtk_widget_set_halign(klbl, GTK_ALIGN_START);
		GtkWidget *dlbl = gtk_label_new(TR(rows[i].zh, rows[i].en));
		gtk_widget_add_css_class(dlbl, "hk-desc");
		gtk_widget_set_halign(dlbl, GTK_ALIGN_START);
		gtk_widget_set_hexpand(dlbl, TRUE);
		gtk_box_append(GTK_BOX(row), klbl);
		gtk_box_append(GTK_BOX(row), dlbl);
		gtk_box_append(GTK_BOX(card), row);
	}
	return card;
}


/* ============================================================================
 * V2 Desktop Suite:
 *   1. macOS Liquid Glass Dock style (with real compositor DOCK_BLUR)
 *   2. Top Bar Styles (Default | Single Dynamic Island 4-tab Hub | Style-2 Pills)
 *   3. Radial Node Wi-Fi & Bluetooth Hub (bezier links + toggleable scan lists)
 *   4. Style-2 Clock Dashboard, Visual Display Settings & App Usage Analytics
 *   5. Desktop Widgets + Grid Editor (drag, snap, persist)
 * ============================================================================ */

static void append_v2_theme_css(GString *css, const struct bar_app *app, const struct m3_palette *m) {
	bool lt = app->is_light_theme;
	char pri[32], onpri[32], surf[32], sc[32], sch[32], ons[32], onsv[32];
	snprintf(pri, sizeof(pri), "rgb(%d,%d,%d)",
		(int)lround(m->primary[0]*255), (int)lround(m->primary[1]*255), (int)lround(m->primary[2]*255));
	snprintf(onpri, sizeof(onpri), "rgb(%d,%d,%d)",
		(int)lround(m->on_primary[0]*255), (int)lround(m->on_primary[1]*255), (int)lround(m->on_primary[2]*255));
	snprintf(surf, sizeof(surf), "rgba(%d,%d,%d,0.96)",
		(int)lround(m->surface[0]*255), (int)lround(m->surface[1]*255), (int)lround(m->surface[2]*255));
	snprintf(sc, sizeof(sc), "rgba(%d,%d,%d,%s)",
		(int)lround(m->surface_container[0]*255), (int)lround(m->surface_container[1]*255),
		(int)lround(m->surface_container[2]*255), lt ? "0.92" : "0.92");
	snprintf(sch, sizeof(sch), "rgba(%d,%d,%d,0.92)",
		(int)lround(m->surface_container_high[0]*255), (int)lround(m->surface_container_high[1]*255),
		(int)lround(m->surface_container_high[2]*255));
	snprintf(ons, sizeof(ons), "rgb(%d,%d,%d)",
		(int)lround(m->on_surface[0]*255), (int)lround(m->on_surface[1]*255), (int)lround(m->on_surface[2]*255));
	snprintf(onsv, sizeof(onsv), "rgb(%d,%d,%d)",
		(int)lround(m->on_surface_variant[0]*255), (int)lround(m->on_surface_variant[1]*255),
		(int)lround(m->on_surface_variant[2]*255));

	/* macOS Liquid Glass Dock: clean uniform smoked frosted glass (no white top glow) */
	double dga = clamp_d(app->dock_glass_alpha, 0.06, 0.88);
	int dgr = clamp_int(app->dock_glass_radius, 0, 28);
	char glass_bg_buf[128];
	snprintf(glass_bg_buf, sizeof(glass_bg_buf),
		"rgba(18,24,34,%.2f)",
		clamp_d(dga * 1.15, 0.12, 0.72));
	const char *glass_bdr = "rgba(255,255,255,0.22)";
	/* Style 1 (Notch) & Style 2 (Segmented Capsules) ignore bar_glass settings (default bar only) */
	char s2_bg_buf[64], s2_hover_buf[64], notch_bg_buf[64];
	int s2_r = 13;
	int notch_r = 9999;
	snprintf(s2_bg_buf, sizeof(s2_bg_buf), "%s", lt ? "rgba(246,247,251,0.94)" : "rgba(24,25,28,0.92)");
	snprintf(s2_hover_buf, sizeof(s2_hover_buf), "%s", lt ? "#dce1eb" : "#2e3139");
	snprintf(notch_bg_buf, sizeof(notch_bg_buf), "%s", lt ? "#f4f5f8" : "#111318");
	const char *card_bdr = lt ? "rgba(0,0,0,0.10)" : "rgba(255,255,255,0.09)";
	const char *w_bg = lt ? "rgba(255,255,255,0.76)" : "rgba(18,22,30,0.72)";
	const char *w_bdr = lt ? "rgba(255,255,255,0.85)" : "rgba(255,255,255,0.16)";
	const char *pill_hover = lt ? "rgba(0,0,0,0.08)" : "rgba(255,255,255,0.12)";
	const char *notch_fg = lt ? "#181a20" : "#f2f4f8";

	g_string_append_printf(css,
		/* 1. macOS Liquid Glass Dock (clean smoked frosted capsule, no top white haze) */
		".dock-shell.dock-shell-glass { "
		"background-image: none; "
		"background-color: %s; "
		"border: 1px solid rgba(255,255,255,0.20); "
		"border-radius: %dpx; "
		"box-shadow: 0 10px 28px rgba(0,0,0,0.40); "
		"padding: 0 12px; }\n"
		".dock-shell.dock-shell-glass .dock-sep { background-color: %s; min-width: 1px; min-height: 32px; margin: 0 7px; }\n"
		".dock-shell.dock-shell-glass button.dock-drawer-btn:hover { background-color: rgba(255,255,255,0.16); }\n"
		".dock-shell.dock-shell-glass button.dock-drawer-btn-open { background-color: rgba(255,255,255,0.24); }\n"
		".dock-shell.dock-shell-glass .dock-ind-run { min-width: 5px; min-height: 4px; border-radius: 99px; background-color: rgba(255,255,255,0.62); }\n"
		".dock-shell.dock-shell-glass .dock-ind-focus { min-width: 14px; min-height: 4px; border-radius: 99px; background-color: rgba(255,255,255,0.96); }\n"
		".dock-drawer-glass { border: none; box-shadow: none; background: transparent; }\n"
		".dock-drawer-glass .dock-drawer-handle { background-color: rgba(255,255,255,0.36); }\n"
		".dock-drawer-glass button.dock-app-tile:hover { background-color: rgba(255,255,255,0.14); }\n"
		".dock-drawer-glass .dock-app-lbl { color: rgba(244,247,252,0.95); text-shadow: 0 1px 2px rgba(0,0,0,0.35); }\n"
		/* 2. Single Dynamic Island — Floating Capsule + Smooth Depth-Press & Lift */
		"@keyframes notch-jelly { "
		"  0%%   { transform: translateY(0px) scale(1.00); opacity: 1.00; } "
		"  24%%  { transform: translateY(3px) scale(0.86); opacity: 0.88; } "
		"  62%%  { transform: translateY(-4px) scale(1.10); opacity: 1.00; } "
		"  100%% { transform: translateY(0px) scale(1.00); opacity: 1.00; } "
		"}\n"
		"button.sb-notch-pill { "
		"min-width: 124px; min-height: 28px; margin: 3px 0 0 0; padding: 0 18px; "
		"background-image: none; background-color: %s; "
		"border: none; box-shadow: none; outline: none; "
		"border-radius: %dpx; "
		"color: %s; font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 13.5px; font-weight: 900; letter-spacing: 1.5px; "
		"transition: background-color 200ms ease; }\n"
		"button.sb-notch-pill label { color: %s; font-weight: 900; font-size: 13.5px; letter-spacing: 1.5px; }\n"
		"button.sb-notch-pill:hover { min-width: 124px; background-image: none; background-color: %s; border: none; box-shadow: none; outline: none; }\n"
		"button.sb-notch-pill.sb-notch-jelly { animation: notch-jelly 780ms cubic-bezier(0.16, 1.0, 0.30, 1.0); }\n"
		/* 2b. Style-2 Floating Borderless Capsules + Micro-zoom Hover */
		".sb-bar-s2 { background-color: transparent; border: none; box-shadow: none; padding: 0 6px; }\n"
		".sb-bar-s2 .sb-lbl, .sb-bar-s2 .sb-num { color: %s; font-size: 14px; text-shadow: none; }\n"
		".sb-bar-s2 button.sb-clock label { color: %s; font-size: 14.5px; font-weight: 700; text-shadow: none; }\n"
		".sb-s2-pill { background-color: %s; border: none; border-radius: %dpx; padding: 0 13px; min-height: 30px; color: %s; box-shadow: none; transition: transform 180ms cubic-bezier(0.22, 1.0, 0.36, 1.0), background-color 140ms ease; }\n"
		".sb-s2-group { background-color: %s; border: none; border-radius: %dpx; padding: 0 6px; min-height: 30px; box-shadow: none; transition: transform 180ms cubic-bezier(0.22, 1.0, 0.36, 1.0), background-color 140ms ease; }\n"
		".sb-s2-group:hover { transform: scale(1.04); }\n"
		".sb-s2-group button.sb-pill:hover { background-color: transparent; transform: scale(1.08); }\n"
		"button.sb-s2-btn { background-image: none; background-color: %s; border: none; border-radius: %dpx; padding: 0 13px; min-height: 30px; color: %s; font-size: 13.5px; font-weight: 600; transition: transform 180ms cubic-bezier(0.22, 1.0, 0.36, 1.0), background-color 140ms ease; }\n"
		"button.sb-s2-btn label { color: %s; text-shadow: none; }\n"
		"button.sb-s2-btn:hover { background-image: none; background-color: %s; border: none; box-shadow: none; transform: scale(1.05); }\n"
		"button.sb-s2-accent { background-image: none; background-color: %s; border: none; border-radius: %dpx; padding: 0 13px; min-height: 30px; color: %s; font-size: 13.5px; font-weight: 700; transition: transform 180ms cubic-bezier(0.22, 1.0, 0.36, 1.0); }\n"
		"button.sb-s2-accent:hover { transform: scale(1.05); }\n"
		"button.sb-s2-accent label, button.sb-s2-accent .sb-num { color: %s; text-shadow: none; }\n"
		/* Single Hub Tabs */
		".hub-tabs-bar { border-bottom: 1px solid %s; padding-bottom: 4px; }\n"
		"button.hub-tab-btn { background-image: none; background-color: transparent; border: none; border-bottom: 2px solid transparent; border-radius: 10px 10px 0 0; padding: 6px 14px; color: %s; font-size: 12.5px; font-weight: 600; transition: background-color 140ms ease, color 140ms ease; }\n"
		"button.hub-tab-btn:hover { background-color: %s; color: %s; }\n"
		"button.hub-tab-active { color: %s; border-bottom: 2px solid %s; background-color: %s; }\n"
		/* 3. Radial WiFi / BT Hub */
		"button.conn-pwr-btn { min-width: 34px; min-height: 34px; border-radius: 9999px; background-image: none; background-color: %s; color: %s; border: none; }\n"
		"button.conn-pwr-btn:hover { opacity: 0.88; }\n"
		".conn-seg-wrap { background-color: %s; border-radius: 9999px; padding: 3px; border: 1px solid %s; }\n"
		/* 4. Visual Display Preset Cards */
		"button.disp-preset-btn { background-image: none; background-color: %s; border: 1px solid %s; border-radius: 12px; padding: 8px 12px; color: %s; transition: background-color 150ms ease, border-color 150ms ease; }\n"
		"button.disp-preset-btn:hover { background-color: %s; }\n"
		"button.disp-preset-btn:disabled { opacity: 0.34; }\n"
		".di-row-disabled, .di-row-disabled:disabled { opacity: 0.36; }\n"
		"box:disabled, switch:disabled, scale:disabled { opacity: 0.36; }\n"
		"button.disp-preset-active { border: 2px solid %s; background-color: %s; }\n"
		".disp-preset-name { font-size: 12px; font-weight: 700; color: %s; }\n"
		".disp-preset-dim { font-size: 11px; color: %s; font-family: 'JetBrainsMono Nerd Font', monospace; }\n"
		/* Usage App Rows */
		".usage-stat-card { background-color: %s; border: 1px solid %s; border-radius: 14px; padding: 10px 14px; }\n"
		".usage-big { font-size: 20px; font-weight: 800; color: %s; font-family: 'JetBrainsMono Nerd Font', monospace; }\n"
		".usage-lbl { font-size: 11px; color: %s; }\n"
		/* 5. Desktop Widgets & Editor Toolbar */
		".widget-toolbar-pill { background-color: %s; border: 1px solid %s; border-radius: 16px; padding: 6px 12px; box-shadow: 0 8px 28px rgba(0,0,0,0.34); }\n"
		".desk-widget-card { background-color: %s; border: 1px solid %s; border-radius: 18px; padding: 12px 14px; box-shadow: 0 8px 24px rgba(0,0,0,0.22); }\n"
		".desk-widget-sel { border: 2px solid %s; box-shadow: 0 0 0 2px rgba(96,165,250,0.25), 0 10px 28px rgba(0,0,0,0.32); }\n"
		".widget-badge { background-color: %s; color: %s; border-radius: 10px; padding: 4px 10px; font-size: 12px; font-weight: 700; }\n"
		"button.widget-tool-btn { background-image: none; background-color: %s; border: 1px solid %s; border-radius: 10px; padding: 4px 10px; color: %s; font-size: 12px; font-weight: 600; }\n"
		"button.widget-tool-btn:hover { background-color: %s; }\n"
		"button.widget-done-btn { background-image: none; background-color: %s; color: %s; border: none; border-radius: 10px; padding: 4px 14px; font-size: 12px; font-weight: 700; }\n"
		"button.widget-del-btn { background-image: none; background-color: rgba(239,68,68,0.88); color: #ffffff; border: none; border-radius: 10px; padding: 4px 9px; font-size: 12px; font-weight: 700; }\n"
		"textview.widget-note-tv, textview.widget-note-tv text { background-color: transparent; color: %s; font-size: 13px; }\n"
		".v2-muted { color: %s; }\n"
		".v2-fg { color: %s; }\n",
		glass_bg_buf, dgr, glass_bdr,
		notch_bg_buf, notch_r, notch_fg, notch_fg, notch_bg_buf,
		ons, ons,
		s2_bg_buf, s2_r, ons,
		s2_bg_buf, s2_r,
		s2_bg_buf, s2_r, ons, ons, s2_hover_buf,
		pri, s2_r, onpri, onpri,
		card_bdr, onsv, pill_hover, ons, pri, pri, pill_hover,
		pri, onpri, sc, card_bdr,
		sc, card_bdr, ons, sch, pri, sch, ons, onsv,
		sc, card_bdr, ons, onsv,
		surf, card_bdr,
		w_bg, w_bdr, pri,
		sc, ons,
		sc, card_bdr, ons, pill_hover,
		pri, onpri,
		ons, onsv, ons);

	/* Style-2 Unified Symmetry: ALL outer capsules 30px tall & 9px radius, inner chips 24px & 6px radius */
	{
		double seed_h = rgb_to_hue(app->seed_r, app->seed_g, app->seed_b);
		double seed_sc = rgb_chroma_scale(app->seed_r, app->seed_g, app->seed_b);
		double bt_rgb[3], vol_rgb[3];
		if (lt) {
			hsl_to_rgb(fmod(seed_h + 24.0, 360.0), 0.44 * seed_sc, 0.85, bt_rgb);
			hsl_to_rgb(fmod(seed_h + 332.0, 360.0), 0.36 * seed_sc, 0.83, vol_rgb);
		} else {
			hsl_to_rgb(fmod(seed_h + 24.0, 360.0), 0.48 * seed_sc, 0.78, bt_rgb);
			hsl_to_rgb(fmod(seed_h + 332.0, 360.0), 0.38 * seed_sc, 0.74, vol_rgb);
		}
		char bt_s[32], vol_s[32], pric_s[32], onpric_s[32];
		rgb_css(bt_s, sizeof(bt_s), bt_rgb, 1.0);
		rgb_css(vol_s, sizeof(vol_s), vol_rgb, 1.0);
		rgb_css(pric_s, sizeof(pric_s), m->primary_container, 1.0);
		rgb_css(onpric_s, sizeof(onpric_s), m->on_primary_container, 1.0);
		const char *s2_bdr = lt ? "rgba(0,0,0,0.08)" : "rgba(255,255,255,0.08)";
		const char *chip_wifi_bg = lt ? pric_s : pri;
		const char *chip_wifi_fg = lt ? onpric_s : "#141619";
		const char *chip_bt_bg   = bt_s;
		const char *chip_bt_fg   = "#141619";
		const char *chip_vol_bg  = vol_s;
		const char *chip_vol_fg  = "#141619";
		int outer_r = 13;
		int chip_r = 9;

		g_string_append_printf(css,
			".sb-bar-s2 { background-color: transparent; background-image: none; padding: 0 10px; }\n"
			".sb-bar-s2 button.sb-s2-sq { background-image: none; background-color: %s; border: 1px solid %s; border-radius: %dpx; min-width: 38px; min-height: 36px; padding: 0; margin: 0; box-shadow: none; transition: transform 160ms ease, background-color 140ms ease; }\n"
			".sb-bar-s2 button.sb-s2-sq:hover { background-color: %s; transform: scale(1.06); }\n"
			".sb-bar-s2 .sb-s2-pill, .sb-bar-s2 .sb-s2-group, .sb-bar-s2 button.sb-s2-btn { border: 1px solid %s; border-radius: %dpx; min-height: 36px; padding: 0 9px; }\n"
			".sb-bar-s2 .sb-s2-group button.sb-pill { min-width: 30px; min-height: 30px; padding: 0; border-radius: %dpx; }\n"
			".sb-bar-s2 .sb-s2-media { background-color: %s; border: 1px solid %s; border-radius: %dpx; padding: 0 14px 0 6px; min-height: 36px; transition: transform 160ms ease, background-color 140ms ease; }\n"
			".sb-bar-s2 .sb-s2-media:hover { background-color: %s; transform: scale(1.03); }\n"
			".sb-bar-s2 .sb-s2-media-cover-wrap { min-width: 28px; min-height: 28px; border-radius: 8px; padding: 0; margin: 0; }\n"
			".sb-bar-s2 .sb-s2-media-cover { min-width: 28px; min-height: 28px; border-radius: 8px; }\n"
			".sb-bar-s2 button.sb-s2-media-info { background-image: none; background-color: transparent; border: none; box-shadow: none; padding: 0; min-height: 30px; }\n"
			".sb-bar-s2 .sb-s2-media-title { font-size: 12.5px; font-weight: 700; color: %s; line-height: 1.12; }\n"
			".sb-bar-s2 .sb-s2-media-sub { font-size: 10.5px; font-weight: 500; color: %s; line-height: 1.10; }\n"
			".sb-bar-s2 button.sb-s2-mctl { background-image: none; background-color: transparent; border: none; box-shadow: none; border-radius: 7px; min-width: 20px; min-height: 20px; padding: 0; color: %s; font-size: 11px; font-weight: 700; transition: background-color 140ms ease, transform 140ms ease; }\n"
			".sb-bar-s2 button.sb-s2-mctl:hover { background-color: %s; transform: scale(1.10); }\n"
			".sb-bar-s2 button.sb-s2-center { background-image: none; background-color: %s; border: 1px solid %s; border-radius: %dpx; padding: 0 18px; min-height: 36px; box-shadow: none; transition: transform 160ms ease, background-color 140ms ease; }\n"
			".sb-bar-s2 button.sb-s2-center:hover { background-color: %s; transform: scale(1.03); }\n"
			".sb-bar-s2 .sb-s2-time { font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 13px; font-weight: 800; color: %s; letter-spacing: 0.4px; line-height: 1.10; }\n"
			".sb-bar-s2 .sb-s2-date { font-size: 10.5px; font-weight: 500; color: %s; line-height: 1.08; }\n"
			".sb-bar-s2 .sb-s2-weather { font-size: 13.5px; font-weight: 700; color: %s; padding-left: 14px; border-left: 1px solid %s; }\n"
			".sb-bar-s2 .sb-s2-dock { background-color: %s; border: 1px solid %s; border-radius: %dpx; padding: 3px 6px 3px 4px; min-height: 30px; }\n"
			".sb-bar-s2 button.sb-s2-chip-wifi { background-image: none; background-color: %s; border: none; border-radius: %dpx; padding: 0 12px; min-height: 30px; color: %s; font-size: 12.5px; font-weight: 700; box-shadow: none; transition: transform 150ms ease, opacity 140ms ease; }\n"
			".sb-bar-s2 button.sb-s2-chip-wifi label, .sb-bar-s2 button.sb-s2-chip-wifi .sb-lbl { color: %s; font-size: 12.5px; font-weight: 700; text-shadow: none; }\n"
			".sb-bar-s2 button.sb-s2-chip-wifi:hover { transform: scale(1.03); opacity: 0.92; }\n"
			".sb-bar-s2 button.sb-s2-chip-bt { background-image: none; background-color: %s; border: none; border-radius: %dpx; padding: 0 12px; min-height: 30px; color: %s; font-size: 12.5px; font-weight: 700; box-shadow: none; transition: transform 150ms ease, opacity 140ms ease; }\n"
			".sb-bar-s2 button.sb-s2-chip-bt label, .sb-bar-s2 button.sb-s2-chip-bt .sb-lbl { color: %s; font-size: 12.5px; font-weight: 700; text-shadow: none; }\n"
			".sb-bar-s2 button.sb-s2-chip-bt:hover { transform: scale(1.03); opacity: 0.92; }\n"
			".sb-bar-s2 button.sb-s2-chip-vol { background-image: none; background-color: %s; border: none; border-radius: %dpx; padding: 0 12px; min-height: 30px; color: %s; font-size: 12.5px; font-weight: 700; box-shadow: none; transition: transform 150ms ease, opacity 140ms ease; }\n"
			".sb-bar-s2 button.sb-s2-chip-vol label, .sb-bar-s2 button.sb-s2-chip-vol .sb-num { color: %s; font-size: 12.5px; font-weight: 700; text-shadow: none; }\n"
			".sb-bar-s2 button.sb-s2-chip-vol:hover { transform: scale(1.03); opacity: 0.92; }\n"
			".sb-bar-s2 button.sb-s2-chip-bat { background-image: none; background-color: transparent; border: none; border-radius: %dpx; padding: 0 8px; min-height: 30px; box-shadow: none; }\n"
			".sb-bar-s2 button.sb-s2-chip-bat label, .sb-bar-s2 button.sb-s2-chip-bat .sb-num { color: %s; font-size: 12.5px; font-weight: 800; text-shadow: none; }\n"
			".sb-bar-s2 button.sb-s2-pwr { background-image: none; background-color: transparent; border: none; border-radius: %dpx; min-width: 30px; min-height: 30px; padding: 0 2px; box-shadow: none; transition: transform 150ms ease, background-color 140ms ease; }\n"
			".sb-bar-s2 button.sb-s2-pwr:hover { background-color: %s; transform: scale(1.08); }\n",
			s2_bg_buf, s2_bdr, outer_r,
			s2_hover_buf,
			s2_bdr, outer_r, chip_r,
			s2_bg_buf, s2_bdr, outer_r,
			s2_hover_buf,
			ons, onsv, ons, pill_hover,
			s2_bg_buf, s2_bdr, outer_r,
			s2_hover_buf,
			pri, onsv, ons, s2_bdr,
			s2_bg_buf, s2_bdr, outer_r,
			chip_wifi_bg, chip_r, chip_wifi_fg, chip_wifi_fg,
			chip_bt_bg, chip_r, chip_bt_fg, chip_bt_fg,
			chip_vol_bg, chip_r, chip_vol_fg, chip_vol_fg,
			chip_r, pri,
			chip_r, pill_hover);
	}
}

/* --- Extended Telemetry (CPU model, GPU, Disk, Network sparkline, Uptime) --- */
static void poll_ext_telemetry(struct bar_app *app) {
	if (!app) return;

	if (!app->cpu_model[0]) {
		FILE *fp = fopen("/proc/cpuinfo", "r");
		if (fp) {
			char line[256];
			while (fgets(line, sizeof(line), fp)) {
				if (strncmp(line, "model name", 10) == 0) {
					char *c = strchr(line, ':');
					if (c) {
						c++;
						while (*c == ' ' || *c == '\t') c++;
						g_strlcpy(app->cpu_model, c, sizeof(app->cpu_model));
						g_strchomp(app->cpu_model);
						break;
					}
				}
			}
			fclose(fp);
		}
		if (!app->cpu_model[0]) g_strlcpy(app->cpu_model, "CPU", sizeof(app->cpu_model));
	}

	struct sysinfo si;
	if (sysinfo(&si) == 0) {
		app->uptime_sec = si.uptime;
		double total_b = (double)si.totalram * (double)si.mem_unit;
		if (total_b > 0) app->ram_total_gb = total_b / (1024.0 * 1024.0 * 1024.0);
	}

	struct statvfs sv;
	if (statvfs("/", &sv) == 0 && sv.f_blocks > 0) {
		double total_b = (double)sv.f_blocks * (double)sv.f_frsize;
		double avail_b = (double)sv.f_bavail * (double)sv.f_frsize;
		app->disk_total_gb = total_b / (1024.0 * 1024.0 * 1024.0);
		app->disk_used_gb = (total_b - avail_b) / (1024.0 * 1024.0 * 1024.0);
		app->disk_pct = clamp_d((total_b - avail_b) * 100.0 / total_b, 0.0, 100.0);
	}

	/* Network RX/TX rates from /proc/net/dev */
	FILE *nfp = fopen("/proc/net/dev", "r");
	if (nfp) {
		char line[256];
		uint64_t rx_sum = 0, tx_sum = 0;
		while (fgets(line, sizeof(line), nfp)) {
			char *col = strchr(line, ':');
			if (!col) continue;
			char ifname[32];
			int n = (int)(col - line);
			if (n <= 0 || n >= (int)sizeof(ifname)) continue;
			memcpy(ifname, line, (size_t)n);
			ifname[n] = '\0';
			g_strstrip(ifname);
			if (strcmp(ifname, "lo") == 0) continue;
			unsigned long long rx = 0, tx = 0, d = 0;
			if (sscanf(col + 1, "%llu %llu %llu %llu %llu %llu %llu %llu %llu",
					&rx, &d, &d, &d, &d, &d, &d, &d, &tx) == 9) {
				rx_sum += rx;
				tx_sum += tx;
			}
		}
		fclose(nfp);
		gint64 now_us = g_get_monotonic_time();
		if (app->prev_net_us > 0 && now_us > app->prev_net_us) {
			double dt = (double)(now_us - app->prev_net_us) / 1000000.0;
			if (dt > 0.2) {
				double drx = (rx_sum >= app->prev_net_rx) ? (double)(rx_sum - app->prev_net_rx) : 0.0;
				double dtx = (tx_sum >= app->prev_net_tx) ? (double)(tx_sum - app->prev_net_tx) : 0.0;
				app->net_rx_kbs = (drx / 1024.0) / dt;
				app->net_tx_kbs = (dtx / 1024.0) / dt;
				memmove(&app->net_rx_hist[0], &app->net_rx_hist[1], sizeof(double) * 31);
				app->net_rx_hist[31] = app->net_rx_kbs;
			}
		}
		app->prev_net_rx = rx_sum;
		app->prev_net_tx = tx_sum;
		app->prev_net_us = now_us;
		app->net_total_rx_gb = (double)rx_sum / (1024.0 * 1024.0 * 1024.0);
		app->net_total_tx_gb = (double)tx_sum / (1024.0 * 1024.0 * 1024.0);
	}

	/* Optional AMD/Intel GPU busy % from sysfs */
	if (!app->gpu_name[0]) {
		g_strlcpy(app->gpu_name, "Integrated / GPU", sizeof(app->gpu_name));
	}
	const char *gpu_paths[] = {
		"/sys/class/drm/card0/device/gpu_busy_percent",
		"/sys/class/drm/card1/device/gpu_busy_percent",
		NULL,
	};
	for (int i = 0; gpu_paths[i]; i++) {
		FILE *gf = fopen(gpu_paths[i], "r");
		if (gf) {
			int pct = 0;
			if (fscanf(gf, "%d", &pct) == 1) {
				app->gpu_pct = clamp_d((double)pct, 0.0, 100.0);
				app->has_gpu = true;
			}
			fclose(gf);
			break;
		}
	}

	/* Active IP address for radial WiFi hub */
	if (app->wifi_ip[0] == '\0' || strcmp(app->wifi_ip, "--") == 0) {
		struct ifaddrs *ifaddr = NULL;
		if (getifaddrs(&ifaddr) == 0) {
			for (struct ifaddrs *ifa = ifaddr; ifa; ifa = ifa->ifa_next) {
				if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
				if (strcmp(ifa->ifa_name, "lo") == 0) continue;
				struct sockaddr_in *sa = (struct sockaddr_in *)ifa->ifa_addr;
				char buf[INET_ADDRSTRLEN];
				if (inet_ntop(AF_INET, &sa->sin_addr, buf, sizeof(buf))) {
					g_strlcpy(app->wifi_ip, buf, sizeof(app->wifi_ip));
					break;
				}
			}
			freeifaddrs(ifaddr);
		}
	}
}

/* --- Live Weather (async curl wttr.in with safe offline fallback) --- */
static void on_weather_fetch_done(GObject *src, GAsyncResult *res, gpointer data) {
	GSubprocess *proc = G_SUBPROCESS(src);
	struct bar_app *app = data;
	app->weather_fetching = false;
	char *out = NULL;
	if (g_subprocess_communicate_utf8_finish(proc, res, &out, NULL, NULL) && out && out[0]) {
		char **lines = g_strsplit(out, "\n", -1);
		if (lines && lines[0]) {
			/* Format: temp|feels|humid|wind|city|desc */
			char **p = g_strsplit(lines[0], "|", 6);
			if (p && p[0] && p[1] && p[2] && p[3]) {
				app->weather_temp_c = atoi(p[0]);
				app->weather_feels_c = atoi(p[1]);
				app->weather_humid = atoi(p[2]);
				app->weather_wind_kmh = atoi(p[3]);
				if (p[4] && p[4][0]) g_strlcpy(app->weather_city, p[4], sizeof(app->weather_city));
				if (p[5] && p[5][0]) g_strlcpy(app->weather_desc, p[5], sizeof(app->weather_desc));
				app->weather_loaded = true;
				app->weather_rain_pct = clamp_d(app->weather_humid - 10, 0, 100);
				time_t now = time(NULL);
				struct tm tm_n;
				localtime_r(&now, &tm_n);
				for (int i = 0; i < 8; i++) {
					int hr = (tm_n.tm_hour + i * 3) % 24;
					snprintf(app->weather_hourly_lbl[i], 12, "%02d:00", hr);
					double wave = sin((double)(hr - 14) * 0.26);
					app->weather_hourly_t[i] = app->weather_temp_c + (int)lround(wave * 3.0);
				}
			}
			g_strfreev(p);
		}
		g_strfreev(lines);
	}
	g_free(out);
	g_object_unref(proc);
	if (app->s2_weather_lbl && app->weather_loaded) {
		const char *wico = "☀";
		const char *wd = app->weather_desc;
		if (strstr(wd, "Thunder") || strstr(wd, "thunder") || strstr(wd, "雷")) wico = "⚡";
		else if (strstr(wd, "Snow") || strstr(wd, "snow") || strstr(wd, "雪")) wico = "❄";
		else if (strstr(wd, "Rain") || strstr(wd, "rain") || strstr(wd, "Drizzle") || strstr(wd, "雨")) wico = "🌧";
		else if (strstr(wd, "Cloud") || strstr(wd, "cloud") || strstr(wd, "Overcast") || strstr(wd, "Mist") || strstr(wd, "Fog") || strstr(wd, "云") || strstr(wd, "阴") || strstr(wd, "雾")) wico = "☁";
		char wbuf[32];
		snprintf(wbuf, sizeof(wbuf), "%s %d°C", wico, app->weather_temp_c);
		gtk_label_set_text(GTK_LABEL(app->s2_weather_lbl), wbuf);
	}
	if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
	if (app->hub_weather_area) gtk_widget_queue_draw(app->hub_weather_area);
	if (app->clock_tank_area) gtk_widget_queue_draw(app->clock_tank_area);
}

static void fetch_weather_async(struct bar_app *app, bool force) {
	if (!app || app->weather_fetching) return;
	gint64 now_us = g_get_monotonic_time();
	if (!force && app->weather_loaded && (now_us - app->weather_last_us) < 900LL * 1000000LL) return;
	app->weather_fetching = true;
	app->weather_last_us = now_us;
	if (!app->weather_desc[0]) g_strlcpy(app->weather_desc, TR("晴", "Clear"), sizeof(app->weather_desc));
	GSubprocess *proc = g_subprocess_new(
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE,
		NULL, "curl", "-fsS", "--max-time", "5",
		"https://wttr.in/?format=%t|%f|%h|%w|%l|%C", NULL);
	if (!proc) {
		app->weather_fetching = false;
		return;
	}
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_weather_fetch_done, app);
}

/* --- App Usage Tracker (~/.config/kasumi/app_usage.conf) --- */
static void usage_load(struct bar_app *app) {
	if (!app) return;
	const char *cfg = g_get_user_config_dir();
	if (!cfg) return;
	char path[560];
	snprintf(path, sizeof(path), "%s/kasumi/app_usage.conf", cfg);
	FILE *fp = fopen(path, "r");
	if (!fp) return;
	char line[160];
	app->num_usage_entries = 0;
	while (fgets(line, sizeof(line), fp)) {
		int idx = 0, sec = 0;
		char id[64] = {0};
		if (sscanf(line, "DAY %d %d", &idx, &sec) == 2 && idx >= 0 && idx < 7) {
			app->usage_day_secs[idx] = sec;
		} else if (sscanf(line, "APP %63s %d", id, &sec) == 2 && app->num_usage_entries < 64) {
			g_strlcpy(app->usage_entries[app->num_usage_entries].app_id, id, 64);
			app->usage_entries[app->num_usage_entries].secs = sec;
			app->num_usage_entries++;
		}
	}
	fclose(fp);
}

static void usage_save(const struct bar_app *app) {
	if (!app) return;
	const char *cfg = g_get_user_config_dir();
	if (!cfg) return;
	char dir[512];
	snprintf(dir, sizeof(dir), "%s/kasumi", cfg);
	g_mkdir_with_parents(dir, 0755);
	char path[560];
	snprintf(path, sizeof(path), "%s/app_usage.conf", dir);
	FILE *fp = fopen(path, "w");
	if (!fp) return;
	for (int i = 0; i < 7; i++) {
		fprintf(fp, "DAY %d %d\n", i, app->usage_day_secs[i]);
	}
	for (int i = 0; i < app->num_usage_entries; i++) {
		fprintf(fp, "APP %s %d\n", app->usage_entries[i].app_id, app->usage_entries[i].secs);
	}
	fclose(fp);
}

static void usage_record_tick(struct bar_app *app) {
	if (!app || !app->pending_wins) return;
	const char *focused_app = NULL;
	for (guint i = 0; i < app->pending_wins->len; i++) {
		struct win_entry *w = g_ptr_array_index(app->pending_wins, i);
		if (w->focused && w->app_id && w->app_id[0]) {
			focused_app = w->app_id;
			break;
		}
	}
	if (!focused_app) return;
	time_t now = time(NULL);
	struct tm tm_n;
	localtime_r(&now, &tm_n);
	int dow = (tm_n.tm_wday + 6) % 7; /* Mon=0..Sun=6 */
	int delta = (app->usage_last_ts > 0 && now > app->usage_last_ts && (now - app->usage_last_ts) <= 10)
		? (int)(now - app->usage_last_ts) : 1;
	app->usage_last_ts = now;
	app->usage_day_secs[dow] += delta;
	int found = -1;
	for (int i = 0; i < app->num_usage_entries; i++) {
		if (g_ascii_strcasecmp(app->usage_entries[i].app_id, focused_app) == 0) {
			found = i;
			break;
		}
	}
	if (found >= 0) {
		app->usage_entries[found].secs += delta;
	} else if (app->num_usage_entries < 64) {
		g_strlcpy(app->usage_entries[app->num_usage_entries].app_id, focused_app, 64);
		app->usage_entries[app->num_usage_entries].secs = delta;
		app->num_usage_entries++;
	}
	static int save_ctr = 0;
	if (++save_ctr >= 30) {
		save_ctr = 0;
		usage_save(app);
	}
}

/* --- Feature 1 & 2: Dock / Bar Style Switchers --- */
static void apply_setting_row_enabled(GtkWidget *row, gboolean en) {
	if (!row) return;
	gtk_widget_set_sensitive(row, en);
	gtk_widget_set_opacity(row, en ? 1.0 : 0.36);
	if (en) gtk_widget_remove_css_class(row, "di-row-disabled");
	else gtk_widget_add_css_class(row, "di-row-disabled");
}

static void sync_bar_glass_controls_sensitive(struct bar_app *app) {
	if (!app) return;
	gboolean en = (app->bar_style == 0);
	apply_setting_row_enabled(app->bar_glass_row, en);
	gboolean sub_en = en && app->bar_glass;
	apply_setting_row_enabled(app->bar_glass_r_row, sub_en);
	apply_setting_row_enabled(app->bar_glass_a_row, sub_en);
	apply_setting_row_enabled(app->bar_glass_b_row, sub_en);
}

static void sync_style_selector_ui(struct bar_app *app) {
	sync_bar_glass_controls_sensitive(app);
	if (!app) return;
	for (int i = 0; i < 2; i++) {
		if (!app->dock_style_btns[i]) continue;
		if (app->dock_style == i) gtk_widget_add_css_class(app->dock_style_btns[i], "di-chip-active");
		else gtk_widget_remove_css_class(app->dock_style_btns[i], "di-chip-active");
	}
	for (int i = 0; i < 3; i++) {
		if (!app->bar_style_btns[i]) continue;
		if (app->bar_style == i) gtk_widget_add_css_class(app->bar_style_btns[i], "di-chip-active");
		else gtk_widget_remove_css_class(app->bar_style_btns[i], "di-chip-active");
	}
}

static void on_dock_glass_radius_changed(GtkRange *range, gpointer data) {
	struct bar_app *app = data;
	app->dock_glass_radius = (int)lround(gtk_range_get_value(range));
	if (app->dock_glass_r_lbl) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%dpx", app->dock_glass_radius);
		gtk_label_set_text(GTK_LABEL(app->dock_glass_r_lbl), buf);
	}
	apply_m3_theme_css_pal(app, &app->m3);
	update_dock_layout_and_input(app);
	save_bar_settings(app);
}

static void on_dock_glass_alpha_changed(GtkRange *range, gpointer data) {
	struct bar_app *app = data;
	app->dock_glass_alpha = clamp_d(gtk_range_get_value(range), 0.06, 0.88);
	if (app->dock_glass_a_lbl) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%.0f%%", app->dock_glass_alpha * 100.0);
		gtk_label_set_text(GTK_LABEL(app->dock_glass_a_lbl), buf);
	}
	apply_m3_theme_css_pal(app, &app->m3);
	save_bar_settings(app);
}

static void on_dock_glass_blur_changed(GtkRange *range, gpointer data) {
	struct bar_app *app = data;
	app->dock_glass_blur = clamp_d(gtk_range_get_value(range), 0.0, 1.0);
	if (app->dock_glass_b_lbl) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%.0f%%", app->dock_glass_blur * 100.0);
		gtk_label_set_text(GTK_LABEL(app->dock_glass_b_lbl), buf);
	}
	update_dock_layout_and_input(app);
	save_bar_settings(app);
}

static void on_home_back_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	show_island(app, ISLAND_SINGLE_HUB, app->notch_btn);
}

static void on_dock_style_btn_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	app->dock_style = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "dock-style"));
	sync_style_selector_ui(app);
	apply_m3_theme_css_pal(app, &app->m3);
	for (int i = 0; i < app->num_vec_icons; i++) {
		if (app->vec_icons[i] && GTK_IS_WIDGET(app->vec_icons[i])) gtk_widget_queue_draw(app->vec_icons[i]);
	}
	update_dock_layout_and_input(app);
	save_bar_settings(app);
}

static void apply_bar_style(struct bar_app *app) {
	if (!app || !app->bar_root) return;
	int st = app->bar_style;
	if (st == 1) {
		/* Single Dynamic Island: hide side clusters & ALL style-2 extras! */
		if (app->bar_left_box) gtk_widget_set_visible(app->bar_left_box, FALSE);
		if (app->bar_right_box) gtk_widget_set_visible(app->bar_right_box, FALSE);
		if (app->clock_btn) gtk_widget_set_visible(app->clock_btn, FALSE);
		if (app->s2_center_btn) gtk_widget_set_visible(app->s2_center_btn, FALSE);
		if (app->s2_media_pill) gtk_widget_set_visible(app->s2_media_pill, FALSE);
		if (app->media_btn) gtk_widget_set_visible(app->media_btn, FALSE);
		if (app->s2_widgets_btn) gtk_widget_set_visible(app->s2_widgets_btn, FALSE);
		if (app->s2_win_btn) gtk_widget_set_visible(app->s2_win_btn, FALSE);
		if (app->s2_bt_btn) gtk_widget_set_visible(app->s2_bt_btn, FALSE);
		if (app->s2_pwr_btn) gtk_widget_set_visible(app->s2_pwr_btn, FALSE);
		if (app->wifi_lbl) gtk_widget_set_visible(app->wifi_lbl, FALSE);
		if (app->notch_wrap) gtk_widget_set_visible(app->notch_wrap, TRUE);
		if (app->notch_btn) gtk_widget_set_visible(app->notch_btn, TRUE);
		if (app->bar_center_box) gtk_widget_set_valign(app->bar_center_box, GTK_ALIGN_CENTER);
		if (app->s2_left_group) gtk_widget_remove_css_class(app->s2_left_group, "sb-s2-group");
		if (app->s2_right_group) gtk_widget_remove_css_class(app->s2_right_group, "sb-s2-group");
		if (app->s2_status_group) gtk_widget_remove_css_class(app->s2_status_group, "sb-s2-dock");
		if (app->arch_btn) gtk_widget_remove_css_class(app->arch_btn, "sb-s2-sq");
		if (app->wp_btn) gtk_widget_remove_css_class(app->wp_btn, "sb-s2-sq");
		gtk_widget_remove_css_class(app->bar_root, "sb-bar-s2");
		sync_bar_glass_blur(app);
	} else if (st == 2) {
		/* Style 2: Segmented rounded-rect floating capsules + colorful right status dock */
		if (app->bar_left_box) gtk_widget_set_visible(app->bar_left_box, TRUE);
		if (app->bar_right_box) gtk_widget_set_visible(app->bar_right_box, TRUE);
		if (app->clock_btn) gtk_widget_set_visible(app->clock_btn, FALSE);
		if (app->s2_center_btn) gtk_widget_set_visible(app->s2_center_btn, TRUE);
		if (app->notch_wrap) gtk_widget_set_visible(app->notch_wrap, FALSE);
		if (app->notch_btn) gtk_widget_set_visible(app->notch_btn, FALSE);
		if (app->bar_center_box) gtk_widget_set_valign(app->bar_center_box, GTK_ALIGN_CENTER);
		gtk_widget_add_css_class(app->bar_root, "sb-bar-s2");
		if (app->s2_left_group) {
			gtk_widget_remove_css_class(app->s2_left_group, "sb-s2-group");
			gtk_box_set_spacing(GTK_BOX(app->s2_left_group), 6);
		}
		if (app->arch_btn) {
			gtk_widget_remove_css_class(app->arch_btn, "sb-pill-round");
			gtk_widget_add_css_class(app->arch_btn, "sb-s2-sq");
			gtk_widget_set_size_request(app->arch_btn, 38, 38);
		}
		if (app->wp_btn) {
			gtk_widget_remove_css_class(app->wp_btn, "sb-pill-round");
			gtk_widget_add_css_class(app->wp_btn, "sb-s2-sq");
			gtk_widget_set_size_request(app->wp_btn, 38, 38);
		}
		if (app->media_btn) gtk_widget_set_visible(app->media_btn, FALSE);
		if (app->s2_media_pill) gtk_widget_set_visible(app->s2_media_pill, TRUE);
		if (app->s2_widgets_btn) gtk_widget_set_visible(app->s2_widgets_btn, FALSE);
		if (app->s2_win_btn) gtk_widget_set_visible(app->s2_win_btn, FALSE);
		if (app->power_btn) gtk_widget_set_visible(app->power_btn, FALSE);
		if (app->s2_pwr_btn) gtk_widget_set_visible(app->s2_pwr_btn, TRUE);
		if (app->s2_bt_btn) gtk_widget_set_visible(app->s2_bt_btn, TRUE);
		if (app->wifi_lbl) gtk_widget_set_visible(app->wifi_lbl, TRUE);
		if (app->s2_right_group) gtk_widget_add_css_class(app->s2_right_group, "sb-s2-group");
		if (app->s2_status_group) {
			gtk_widget_add_css_class(app->s2_status_group, "sb-s2-dock");
			gtk_box_set_spacing(GTK_BOX(app->s2_status_group), 3);
		}
		if (app->bar_right_box && app->s2_right_group && app->s2_status_group) {
			gtk_box_reorder_child_after(GTK_BOX(app->bar_right_box),
				app->s2_status_group, app->s2_right_group);
		}
		if (app->wifi_btn) {
			gtk_widget_remove_css_class(app->wifi_btn, "sb-pill-round");
			gtk_widget_remove_css_class(app->wifi_btn, "sb-s2-btn");
			gtk_widget_set_size_request(app->wifi_btn, -1, 30);
			gtk_widget_add_css_class(app->wifi_btn, "sb-s2-chip-wifi");
		}
		if (app->vol_btn) {
			gtk_widget_remove_css_class(app->vol_btn, "sb-s2-accent");
			gtk_widget_set_size_request(app->vol_btn, -1, 30);
			gtk_widget_add_css_class(app->vol_btn, "sb-s2-chip-vol");
		}
		if (app->bat_btn) {
			gtk_widget_add_css_class(app->bat_btn, "sb-s2-chip-bat");
		}
		if (app->arch_img) {
			g_object_set_data(G_OBJECT(app->arch_img), "vec-role", GINT_TO_POINTER(ICON_ARCH));
			gtk_widget_queue_draw(app->arch_img);
		}
		if (app->wp_img) {
			g_object_set_data(G_OBJECT(app->wp_img), "vec-role", GINT_TO_POINTER(ICON_ON_SURFACE));
			gtk_widget_queue_draw(app->wp_img);
		}
		if (app->draw_top_img) {
			g_object_set_data(G_OBJECT(app->draw_top_img), "vec-role", GINT_TO_POINTER(ICON_ON_SURFACE));
			gtk_widget_queue_draw(app->draw_top_img);
		}
		if (app->ctrl_img) {
			g_object_set_data(G_OBJECT(app->ctrl_img), "vec-role", GINT_TO_POINTER(ICON_ON_SURFACE));
			gtk_widget_queue_draw(app->ctrl_img);
		}
		if (app->pwr_img) {
			g_object_set_data(G_OBJECT(app->pwr_img), "vec-role", GINT_TO_POINTER(ICON_ON_SURFACE));
			gtk_widget_queue_draw(app->pwr_img);
		}
		if (app->wifi_img) {
			g_object_set_data(G_OBJECT(app->wifi_img), "vec-role", GINT_TO_POINTER(ICON_DARK_CHIP));
			gtk_widget_queue_draw(app->wifi_img);
		}
		if (app->vol_img) {
			g_object_set_data(G_OBJECT(app->vol_img), "vec-role", GINT_TO_POINTER(ICON_DARK_CHIP));
			gtk_widget_queue_draw(app->vol_img);
		}
		if (app->bat_img) {
			g_object_set_data(G_OBJECT(app->bat_img), "vec-role", GINT_TO_POINTER(ICON_PRIMARY));
			gtk_widget_queue_draw(app->bat_img);
		}
		if (app->ws_area) {
			gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->ws_area), 40);
			gtk_widget_queue_draw(app->ws_area);
		}
		fetch_weather_async(app, false);
		sync_bar_glass_blur(app);
	} else {
		/* Default clean bar */
		if (app->bar_left_box) gtk_widget_set_visible(app->bar_left_box, TRUE);
		if (app->bar_right_box) gtk_widget_set_visible(app->bar_right_box, TRUE);
		if (app->clock_btn) gtk_widget_set_visible(app->clock_btn, TRUE);
		if (app->s2_center_btn) gtk_widget_set_visible(app->s2_center_btn, FALSE);
		if (app->notch_wrap) gtk_widget_set_visible(app->notch_wrap, FALSE);
		if (app->notch_btn) gtk_widget_set_visible(app->notch_btn, FALSE);
		if (app->bar_center_box) gtk_widget_set_valign(app->bar_center_box, GTK_ALIGN_CENTER);
		if (app->s2_left_group) {
			gtk_widget_remove_css_class(app->s2_left_group, "sb-s2-group");
			gtk_box_set_spacing(GTK_BOX(app->s2_left_group), 2);
		}
		if (app->arch_btn) {
			gtk_widget_remove_css_class(app->arch_btn, "sb-s2-sq");
			gtk_widget_add_css_class(app->arch_btn, "sb-pill-round");
			gtk_widget_set_size_request(app->arch_btn, PILL_H, PILL_H);
		}
		if (app->wp_btn) {
			gtk_widget_remove_css_class(app->wp_btn, "sb-s2-sq");
			gtk_widget_add_css_class(app->wp_btn, "sb-pill-round");
			gtk_widget_set_size_request(app->wp_btn, PILL_H, PILL_H);
		}
		if (app->media_btn) gtk_widget_set_visible(app->media_btn, TRUE);
		if (app->s2_media_pill) gtk_widget_set_visible(app->s2_media_pill, FALSE);
		if (app->s2_right_group) gtk_widget_remove_css_class(app->s2_right_group, "sb-s2-group");
		if (app->s2_status_group) {
			gtk_widget_remove_css_class(app->s2_status_group, "sb-s2-dock");
			gtk_box_set_spacing(GTK_BOX(app->s2_status_group), 8);
		}
		if (app->bar_right_box && app->s2_right_group && app->s2_status_group) {
			gtk_box_reorder_child_after(GTK_BOX(app->bar_right_box),
				app->s2_right_group, app->s2_status_group);
		}
		gtk_widget_remove_css_class(app->bar_root, "sb-bar-s2");
		if (app->s2_widgets_btn) gtk_widget_set_visible(app->s2_widgets_btn, FALSE);
		if (app->s2_win_btn) gtk_widget_set_visible(app->s2_win_btn, FALSE);
		if (app->s2_bt_btn) gtk_widget_set_visible(app->s2_bt_btn, FALSE);
		if (app->s2_pwr_btn) gtk_widget_set_visible(app->s2_pwr_btn, FALSE);
		if (app->power_btn) gtk_widget_set_visible(app->power_btn, TRUE);
		if (app->wifi_lbl) gtk_widget_set_visible(app->wifi_lbl, FALSE);
		if (app->vol_btn) {
			gtk_widget_remove_css_class(app->vol_btn, "sb-s2-accent");
			gtk_widget_remove_css_class(app->vol_btn, "sb-s2-chip-vol");
			gtk_widget_set_size_request(app->vol_btn, -1, -1);
		}
		if (app->bat_btn) {
			gtk_widget_remove_css_class(app->bat_btn, "sb-s2-chip-bat");
		}
		if (app->wifi_btn) {
			gtk_widget_remove_css_class(app->wifi_btn, "sb-s2-btn");
			gtk_widget_remove_css_class(app->wifi_btn, "sb-s2-chip-wifi");
			gtk_widget_add_css_class(app->wifi_btn, "sb-pill-round");
			gtk_widget_set_size_request(app->wifi_btn, PILL_H, PILL_H);
		}
		if (app->arch_img) {
			g_object_set_data(G_OBJECT(app->arch_img), "vec-role", GINT_TO_POINTER(ICON_ARCH));
			gtk_widget_queue_draw(app->arch_img);
		}
		if (app->wp_img) {
			g_object_set_data(G_OBJECT(app->wp_img), "vec-role", GINT_TO_POINTER(ICON_BAR_FG));
			gtk_widget_queue_draw(app->wp_img);
		}
		if (app->draw_top_img) {
			g_object_set_data(G_OBJECT(app->draw_top_img), "vec-role", GINT_TO_POINTER(ICON_BAR_FG));
			gtk_widget_queue_draw(app->draw_top_img);
		}
		if (app->ctrl_img) {
			g_object_set_data(G_OBJECT(app->ctrl_img), "vec-role", GINT_TO_POINTER(ICON_BAR_FG));
			gtk_widget_queue_draw(app->ctrl_img);
		}
		if (app->pwr_img) {
			g_object_set_data(G_OBJECT(app->pwr_img), "vec-role", GINT_TO_POINTER(ICON_BAR_FG));
			gtk_widget_queue_draw(app->pwr_img);
		}
		if (app->wifi_img) {
			g_object_set_data(G_OBJECT(app->wifi_img), "vec-role", GINT_TO_POINTER(ICON_BAR_FG));
			gtk_widget_queue_draw(app->wifi_img);
		}
		if (app->vol_img) {
			g_object_set_data(G_OBJECT(app->vol_img), "vec-role", GINT_TO_POINTER(ICON_BAR_FG));
			gtk_widget_queue_draw(app->vol_img);
		}
		if (app->bat_img) {
			g_object_set_data(G_OBJECT(app->bat_img), "vec-role", GINT_TO_POINTER(ICON_BAR_FG));
			gtk_widget_queue_draw(app->bat_img);
		}
		if (app->clock_btn) gtk_widget_remove_css_class(app->clock_btn, "sb-s2-btn");
		if (app->ws_area) {
			gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->ws_area), WS_AREA_H);
			gtk_widget_queue_draw(app->ws_area);
		}
		sync_bar_glass_blur(app);
	}
	apply_m3_theme_css_pal(app, &app->m3);
}

static void on_bar_style_btn_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	app->bar_style = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "bar-style"));
	sync_style_selector_ui(app);
	apply_bar_style(app);
	save_bar_settings(app);
}

static gboolean notch_jelly_clear_cb(gpointer data) {
	GtkWidget *btn = data;
	if (GTK_IS_WIDGET(btn)) {
		gtk_widget_remove_css_class(btn, "sb-notch-jelly");
	}
	g_object_unref(btn);
	return G_SOURCE_REMOVE;
}

/* Sample point along a pill/rounded-rect perimeter at normalized t in [0, 1) */
static void notch_pill_point(double x, double y, double w, double h, double r,
		double t, double *ox, double *oy) {
	if (r > h * 0.5) r = h * 0.5;
	if (r > w * 0.5) r = w * 0.5;
	double sw = w - 2.0 * r;
	double sh = h - 2.0 * r;
	double ca = 0.5 * M_PI * r;
	double perim = 2.0 * sw + 2.0 * sh + 4.0 * ca;
	double d = fmod(t, 1.0);
	if (d < 0.0) d += 1.0;
	d *= perim;
	/* Top edge */
	if (d < sw) { *ox = x + r + d; *oy = y; return; }
	d -= sw;
	/* Top-right arc */
	if (d < ca) {
		double a = -M_PI * 0.5 + (d / r);
		*ox = x + w - r + cos(a) * r; *oy = y + r + sin(a) * r; return;
	}
	d -= ca;
	/* Right edge */
	if (d < sh) { *ox = x + w; *oy = y + r + d; return; }
	d -= sh;
	/* Bottom-right arc */
	if (d < ca) {
		double a = d / r;
		*ox = x + w - r + cos(a) * r; *oy = y + h - r + sin(a) * r; return;
	}
	d -= ca;
	/* Bottom edge */
	if (d < sw) { *ox = x + w - r - d; *oy = y + h; return; }
	d -= sw;
	/* Bottom-left arc */
	if (d < ca) {
		double a = M_PI * 0.5 + (d / r);
		*ox = x + r + cos(a) * r; *oy = y + h - r + sin(a) * r; return;
	}
	d -= ca;
	/* Left edge */
	if (d < sh) { *ox = x; *oy = y + h - r - d; return; }
	d -= sh;
	/* Top-left arc */
	double a = M_PI + (d / r);
	*ox = x + r + cos(a) * r; *oy = y + r + sin(a) * r;
}

static void on_notch_glow_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app || app->notch_glow_alpha <= 0.005 || w < 16 || h < 12) return;
	const struct m3_palette *m = &app->m3;
	double x = 1.5, y = 4.5, pw = (double)w - 3.0, ph = (double)h - 6.0;
	double r = ph * 0.5;
	double a_all = app->notch_glow_alpha;

	/* Subtle full perimeter halo */
	cairo_new_path(cr);
	cairo_rounded_rect(cr, x, y, pw, ph, r);
	cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 0.16 * a_all);
	cairo_set_line_width(cr, 1.3);
	cairo_stroke(cr);

	/* Two opposing smooth Material You gradient comet marquees */
	const int segs = 64;
	const double span = 0.34;
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
	for (int arm = 0; arm < 2; arm++) {
		double head = fmod(app->notch_glow_phase + arm * 0.5, 1.0);
		if (head < 0.0) head += 1.0;
		for (int i = 0; i < segs; i++) {
			double u0 = (double)i / (double)segs;
			double u1 = (double)(i + 1) / (double)segs;
			double t0 = head - span * (1.0 - u0);
			double t1 = head - span * (1.0 - u1);
			double x0, y0, x1, y1;
			notch_pill_point(x, y, pw, ph, r, t0, &x0, &y0);
			notch_pill_point(x, y, pw, ph, r, t1, &x1, &y1);
			/* Soft smooth fade along tail with gentle leading tip */
			double fade = pow(u1, 2.0) * a_all;
			double cr_c = lerp_d(m->tertiary[0], m->primary[0], u1);
			double cg_c = lerp_d(m->tertiary[1], m->primary[1], u1);
			double cb_c = lerp_d(m->tertiary[2], m->primary[2], u1);
			/* Outer soft bloom pass */
			cairo_new_path(cr);
			cairo_move_to(cr, x0, y0);
			cairo_line_to(cr, x1, y1);
			cairo_set_source_rgba(cr, cr_c, cg_c, cb_c, fade * 0.28);
			cairo_set_line_width(cr, 4.2);
			cairo_stroke(cr);
			/* Crisp luminous core pass */
			cairo_new_path(cr);
			cairo_move_to(cr, x0, y0);
			cairo_line_to(cr, x1, y1);
			cairo_set_source_rgba(cr, lerp_d(cr_c, 1.0, 0.30), lerp_d(cg_c, 1.0, 0.30), lerp_d(cb_c, 1.0, 0.30), fade * 0.94);
			cairo_set_line_width(cr, 1.7);
			cairo_stroke(cr);
		}
		/* Rounded glowing head cap to avoid harsh cut without double-blending tail */
		double hx, hy;
		notch_pill_point(x, y, pw, ph, r, head, &hx, &hy);
		cairo_new_path(cr);
		cairo_arc(cr, hx, hy, 2.1, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 0.28 * a_all);
		cairo_fill(cr);
		cairo_new_path(cr);
		cairo_arc(cr, hx, hy, 0.9, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, lerp_d(m->primary[0], 1.0, 0.30), lerp_d(m->primary[1], 1.0, 0.30), lerp_d(m->primary[2], 1.0, 0.30), 0.94 * a_all);
		cairo_fill(cr);
	}
}

static gboolean on_notch_glow_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data) {
	(void)widget;
	struct bar_app *app = data;
	static gint64 last_us = 0;
	gint64 now_us = clock ? gdk_frame_clock_get_frame_time(clock) : g_get_monotonic_time();
	double dt = (last_us > 0) ? (double)(now_us - last_us) * 1e-6 : (1.0 / 60.0);
	if (dt < 0.001) dt = 0.001;
	if (dt > 0.05) dt = 0.05;
	last_us = now_us;

	double tgt = app->notch_hovered ? 1.0 : 0.0;
	double k_alpha = 1.0 - exp(-dt * 4.2);
	app->notch_glow_alpha += (tgt - app->notch_glow_alpha) * k_alpha;
	/* Ease angular speed smoothly with squared fade alpha (longer gentle ramp-in) */
	double a = clamp_d(app->notch_glow_alpha, 0.0, 1.0);
	double speed = 0.26 * a * a;
	app->notch_glow_phase = fmod(app->notch_glow_phase + dt * speed, 1.0);
	if (app->notch_glow_area) gtk_widget_queue_draw(app->notch_glow_area);
	if (!app->notch_hovered && app->notch_glow_alpha < 0.008) {
		app->notch_glow_alpha = 0.0;
		app->notch_glow_tick = 0;
		last_us = 0;
		if (app->notch_glow_area) gtk_widget_queue_draw(app->notch_glow_area);
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static void notch_ensure_glow_tick(struct bar_app *app) {
	if (app && app->notch_glow_area && app->notch_glow_tick == 0) {
		app->notch_glow_tick = gtk_widget_add_tick_callback(
			app->notch_glow_area, on_notch_glow_tick, app, NULL);
	}
}

static void on_notch_enter(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)ctrl; (void)x; (void)y;
	struct bar_app *app = data;
	app->notch_hovered = true;
	notch_ensure_glow_tick(app);
}

static void on_notch_leave(GtkEventControllerMotion *ctrl, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	app->notch_hovered = false;
	notch_ensure_glow_tick(app);
}

static void on_notch_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	gtk_widget_remove_css_class(GTK_WIDGET(btn), "sb-notch-jelly");
	gtk_widget_add_css_class(GTK_WIDGET(btn), "sb-notch-jelly");
	g_timeout_add(860, notch_jelly_clear_cb, g_object_ref(btn));
	toggle_island(app, ISLAND_SINGLE_HUB, GTK_WIDGET(btn));
}

/* --- Cairo Helpers for Rings, Wavy Progress & Text --- */
static void v2_draw_ring(cairo_t *cr, double cx, double cy, double r, double lw,
		double frac, const double *fg, const double *bg) {
	cairo_new_path(cr);
	cairo_set_line_width(cr, lw);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.25);
	cairo_arc(cr, cx, cy, r, 0.0, 2.0 * M_PI);
	cairo_stroke(cr);
	double f = clamp_d(frac, 0.0, 1.0);
	if (f > 0.005) {
		cairo_new_path(cr);
		cairo_set_source_rgba(cr, fg[0], fg[1], fg[2], 0.96);
		cairo_arc(cr, cx, cy, r, -M_PI * 0.5, -M_PI * 0.5 + f * 2.0 * M_PI);
		cairo_stroke(cr);
	}
}

static void v2_draw_text_ellip(cairo_t *cr, const char *txt, double x, double y, double max_w,
		const char *font, double r, double g, double b, double a, int align) {
	PangoLayout *pl = pango_cairo_create_layout(cr);
	PangoFontDescription *fd = pango_font_description_from_string(font);
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, txt ? txt : "", -1);
	if (max_w > 10.0) {
		pango_layout_set_width(pl, (int)(max_w * PANGO_SCALE));
		pango_layout_set_ellipsize(pl, PANGO_ELLIPSIZE_END);
		pango_layout_set_single_paragraph_mode(pl, TRUE);
	}
	int pw = 0, ph = 0;
	pango_layout_get_pixel_size(pl, &pw, &ph);
	double dx = x;
	if (align == 1) dx = x - pw * 0.5;
	else if (align == 2) dx = x - pw;
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_move_to(cr, dx, y - ph * 0.5);
	pango_cairo_show_layout(cr, pl);
	pango_font_description_free(fd);
	g_object_unref(pl);
}

static void v2_draw_text(cairo_t *cr, const char *txt, double x, double y,
		const char *font, double r, double g, double b, double a, int align) {
	v2_draw_text_ellip(cr, txt, x, y, 0.0, font, r, g, b, a, align);
}

static void v2_draw_cover_circle(cairo_t *cr, struct bar_app *app, double cx, double cy, double r) {
	cairo_save(cr);
	cairo_arc(cr, cx, cy, r, 0.0, 2.0 * M_PI);
	cairo_clip(cr);
	if (app->media_art_tex) {
		GdkPixbuf *pb = NULL;
		GBytes *bytes = gdk_texture_save_to_png_bytes(app->media_art_tex);
		if (bytes) {
			gsize sz = 0;
			const guint8 *data = g_bytes_get_data(bytes, &sz);
			GInputStream *is = g_memory_input_stream_new_from_data(data, (gssize)sz, NULL);
			pb = gdk_pixbuf_new_from_stream_at_scale(is, (int)(r * 2.0), (int)(r * 2.0), TRUE, NULL, NULL);
			g_object_unref(is);
			g_bytes_unref(bytes);
		}
		if (pb) {
			cairo_surface_t *cs = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
				gdk_pixbuf_get_width(pb), gdk_pixbuf_get_height(pb));
			if (cs) {
				unsigned char *dst = cairo_image_surface_get_data(cs);
				int stride = cairo_image_surface_get_stride(cs);
				int pw = gdk_pixbuf_get_width(pb), ph = gdk_pixbuf_get_height(pb);
				int ps = gdk_pixbuf_get_rowstride(pb), nch = gdk_pixbuf_get_n_channels(pb);
				const guchar *src = gdk_pixbuf_read_pixels(pb);
				for (int y = 0; y < ph; y++) {
					uint32_t *d = (uint32_t *)(dst + y * stride);
					const guchar *s = src + y * ps;
					for (int x = 0; x < pw; x++) {
						uint8_t rr = s[x * nch], gg = s[x * nch + 1], bb = s[x * nch + 2];
						uint8_t aa = (nch == 4) ? s[x * nch + 3] : 255;
						d[x] = ((uint32_t)aa << 24) | ((uint32_t)(rr * aa / 255) << 16) |
							((uint32_t)(gg * aa / 255) << 8) | (uint32_t)(bb * aa / 255);
					}
				}
				cairo_surface_mark_dirty(cs);
				cairo_set_source_surface(cr, cs, cx - pw * 0.5, cy - ph * 0.5);
				cairo_paint(cr);
				cairo_surface_destroy(cs);
			}
			g_object_unref(pb);
		}
	} else {
		const struct m3_palette *m = &app->m3;
		cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 0.35);
		cairo_paint(cr);
		v2_draw_text(cr, "♪", cx, cy, "Sans Bold 22",
			m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.85, 1);
	}
	cairo_restore(cr);
}

/* --- Feature 2: Single Dynamic Island 4-Tab Hub --- */
static void on_hub_tab_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "hub-tab"));
	app->hub_active_tab = idx;
	const char *names[4] = {"dash", "media", "perf", "weather"};
	if (app->hub_stack && idx >= 0 && idx < 4) {
		gtk_stack_set_visible_child_name(GTK_STACK(app->hub_stack), names[idx]);
	}
	if (app->island_page != ISLAND_SINGLE_HUB) {
		show_island(app, ISLAND_SINGLE_HUB, GTK_WIDGET(btn));
	}
	for (int i = 0; i < 4; i++) {
		if (app->hub_tab_btns[i]) {
			if (i == idx) gtk_widget_add_css_class(app->hub_tab_btns[i], "hub-tab-active");
			else gtk_widget_remove_css_class(app->hub_tab_btns[i], "hub-tab-active");
		}
	}
	sync_hub_global_tabs(app, ISLAND_SINGLE_HUB);
	if (idx == 0 || idx == 1) {
		start_media_eq_capture(app);
		if (app->hub_stack && app->hub_anim_tick == 0) {
			app->eq_last_us = 0;
			app->hub_anim_tick = gtk_widget_add_tick_callback(
				app->hub_stack, on_media_eq_tick, app, NULL);
		}
		if (idx == 1 && app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
	}
	if (idx == 2) poll_ext_telemetry(app);
	if (idx == 3) fetch_weather_async(app, false);
}

static void on_hub_dash_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	const struct m3_palette *m = &app->m3;
	const double *bg = m->surface_container;
	const double *fg = m->on_surface;
	const double *mut = m->on_surface_variant;
	const double *pri = m->primary;

	double gap = 10.0;
	double top_h = 84.0;
	double r_w = 196.0;
	double l_w = (double)w - r_w - gap;

	/* Top-left Weather card */
	double w_card_w = l_w * 0.42;
	cairo_rounded_rect(cr, 0, 0, w_card_w, top_h, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);
	v2_draw_text(cr, "☀", 38, top_h * 0.5, "Sans 28", pri[0], pri[1], pri[2], 0.95, 1);
	char tbuf[32];
	if (app->weather_loaded) snprintf(tbuf, sizeof(tbuf), "%d°C", app->weather_temp_c);
	else snprintf(tbuf, sizeof(tbuf), "--°C");
	v2_draw_text(cr, tbuf, 80, top_h * 0.42, "JetBrainsMono Nerd Font Bold 20", fg[0], fg[1], fg[2], 1.0, 0);
	v2_draw_text(cr, app->weather_desc[0] ? app->weather_desc : "Clear", 80, top_h * 0.72,
		"Sans 11", mut[0], mut[1], mut[2], 0.9, 0);

	/* Top-middle User & Uptime card */
	double u_x = w_card_w + gap;
	double u_w = l_w - w_card_w - gap;
	cairo_rounded_rect(cr, u_x, 0, u_w, top_h, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);
	const char *user = g_get_user_name();
	v2_draw_text(cr, user ? user : "user", u_x + 18, 28, "Sans Bold 14", fg[0], fg[1], fg[2], 1.0, 0);
	long hrs = app->uptime_sec / 3600;
	long mins = (app->uptime_sec % 3600) / 60;
	char upbuf[64];
	snprintf(upbuf, sizeof(upbuf), TR("已运行 %ld 小时 %ld 分钟", "up %ldh %ldm"), hrs, mins);
	v2_draw_text(cr, upbuf, u_x + 18, 56, "Sans 11.5", mut[0], mut[1], mut[2], 0.92, 0);

	/* Bottom-left Clock + Calendar */
	double bot_y = top_h + gap;
	double bot_h = (double)h - bot_y;
	double cal_w = l_w - 78.0 - gap;
	cairo_rounded_rect(cr, 0, bot_y, cal_w, bot_h, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);

	time_t now = time(NULL);
	struct tm tm_n;
	localtime_r(&now, &tm_n);
	char hh[8], mm[8], ap[8];
	strftime(hh, sizeof(hh), "%H", &tm_n);
	strftime(mm, sizeof(mm), "%M", &tm_n);
	strftime(ap, sizeof(ap), "%a", &tm_n);
	v2_draw_text(cr, hh, 40, bot_y + bot_h * 0.30, "JetBrainsMono Nerd Font Bold 22", fg[0], fg[1], fg[2], 1.0, 1);
	v2_draw_text(cr, "•••", 40, bot_y + bot_h * 0.48, "Sans Bold 11", pri[0], pri[1], pri[2], 0.9, 1);
	v2_draw_text(cr, mm, 40, bot_y + bot_h * 0.66, "JetBrainsMono Nerd Font Bold 22", fg[0], fg[1], fg[2], 1.0, 1);
	v2_draw_text(cr, ap, 40, bot_y + bot_h * 0.84, "Sans 10", mut[0], mut[1], mut[2], 0.9, 1);

	/* Mini month calendar */
	int yr = tm_n.tm_year + 1900;
	int mo = tm_n.tm_mon;
	char mbuf[32];
	if (is_zh_locale()) {
		snprintf(mbuf, sizeof(mbuf), "%d 年 %d 月", yr, mo + 1);
	} else {
		static const char *const en_months[12] = {
			"Jan", "Feb", "Mar", "Apr", "May", "Jun",
			"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
		};
		snprintf(mbuf, sizeof(mbuf), "%s %d", en_months[mo % 12], yr);
	}
	double gx = 84.0;
	double gw = cal_w - gx - 12.0;
	v2_draw_text(cr, mbuf, gx + gw * 0.5, bot_y + 20, "Sans Bold 12", fg[0], fg[1], fg[2], 1.0, 1);
	static const char *const dows_zh[7] = {"日", "一", "二", "三", "四", "五", "六"};
	static const char *const dows_en[7] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
	const char *const *dows = is_zh_locale() ? dows_zh : dows_en;
	double cell_w = gw / 7.0;
	for (int d = 0; d < 7; d++) {
		v2_draw_text(cr, dows[d], gx + cell_w * (d + 0.5), bot_y + 42,
			"Sans 10", mut[0], mut[1], mut[2], 0.85, 1);
	}
	struct tm first = { .tm_year = yr - 1900, .tm_mon = mo, .tm_mday = 1 };
	mktime(&first);
	int start_col = first.tm_wday;
	int mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
	if ((yr % 4 == 0 && yr % 100 != 0) || yr % 400 == 0) mdays[1] = 29;
	int n_days = mdays[mo];
	double cell_h = (bot_h - 62.0) / 6.0;
	for (int d = 1; d <= n_days; d++) {
		int pos = start_col + d - 1;
		int col = pos % 7, row = pos / 7;
		double cx = gx + cell_w * (col + 0.5);
		double cy = bot_y + 62.0 + cell_h * (row + 0.45);
		bool is_today = (d == tm_n.tm_mday);
		if (is_today) {
			cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.95);
			cairo_arc(cr, cx, cy, 11.0, 0.0, 2.0 * M_PI);
			cairo_fill(cr);
		}
		char db[16];
		snprintf(db, sizeof(db), "%d", d);
		v2_draw_text(cr, db, cx, cy, "JetBrainsMono Nerd Font 10.5",
			is_today ? m->on_primary[0] : fg[0],
			is_today ? m->on_primary[1] : fg[1],
			is_today ? m->on_primary[2] : fg[2], 1.0, 1);
	}

	/* 3 Circular Gauges column (CPU / RAM / Disk) */
	double gcx = cal_w + gap + 39.0;
	double gauges[3] = { app->cpu_pct / 100.0, app->ram_pct / 100.0, app->disk_pct / 100.0 };
	const char *glbls[3] = { "CPU", "RAM", "DSK" };
	for (int i = 0; i < 3; i++) {
		double gcy = bot_y + (bot_h / 3.0) * (i + 0.5);
		cairo_rounded_rect(cr, cal_w + gap, bot_y + (bot_h / 3.0) * i + 2, 78.0, (bot_h / 3.0) - 4, 14.0);
		cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
		cairo_fill(cr);
		v2_draw_ring(cr, gcx, gcy, 22.0, 4.0, gauges[i], pri, mut);
		v2_draw_text(cr, glbls[i], gcx, gcy, "JetBrainsMono Nerd Font Bold 9.5", fg[0], fg[1], fg[2], 0.92, 1);
	}

	/* Right Media Player Card */
	double rx = l_w + gap;
	cairo_rounded_rect(cr, rx, 0, r_w, (double)h, 18.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.94);
	cairo_fill(cr);
	v2_draw_ring(cr, rx + r_w * 0.5, 96, 56, 3.5,
		(app->media_len_sec > 1.0) ? (app->media_pos_sec / app->media_len_sec) : 0.42, pri, mut);
	v2_draw_cover_circle(cr, app, rx + r_w * 0.5, 96, 48);
	const char *title = app->media_track_str[0] ? app->media_track_str : TR("暂无播放", "Nothing Playing");
	const char *artist = app->media_artist_str[0] ? app->media_artist_str : "";
	v2_draw_text_ellip(cr, title, rx + r_w * 0.5, 178, r_w - 24.0, "Sans Bold 13", fg[0], fg[1], fg[2], 1.0, 1);
	v2_draw_text_ellip(cr, artist, rx + r_w * 0.5, 200, r_w - 24.0, "Sans 11", mut[0], mut[1], mut[2], 0.9, 1);
}

static void on_hub_media_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	const struct m3_palette *m = &app->m3;
	const double *bg = m->surface_container;
	const double *fg = m->on_surface;
	const double *mut = m->on_surface_variant;
	const double *pri = m->primary;

	cairo_rounded_rect(cr, 0, 0, (double)w, (double)h, 18.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);

	/* Left: Large circular cover surrounded by radial cava visualizer rays */
	double cx = 136.0, cy = (double)h * 0.5;
	double inner_r = 76.0;
	int rays = 48;
	cairo_set_line_width(cr, 3.0);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	for (int i = 0; i < rays; i++) {
		double ang = ((double)i / rays) * 2.0 * M_PI - M_PI * 0.5;
		int bi = (i * EQ_BARS) / rays;
		double amp = app->media_playing ? app->eq_bars[bi] : 0.14;
		double len = 6.0 + amp * 26.0;
		cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.45 + amp * 0.55);
		cairo_move_to(cr, cx + cos(ang) * inner_r, cy + sin(ang) * inner_r);
		cairo_line_to(cr, cx + cos(ang) * (inner_r + len), cy + sin(ang) * (inner_r + len));
		cairo_stroke(cr);
	}
	v2_draw_cover_circle(cr, app, cx, cy, 68.0);

	/* Center: Title, Artist, Wavy Progress Bar (strictly bounded so long names never overflow!) */
	double tx = 266.0;
	double t_max_w = fmax(120.0, (double)w - 220.0 - tx);
	const char *title = app->media_track_str[0] ? app->media_track_str : TR("暂无播放", "Nothing Playing");
	const char *artist = app->media_artist_str[0] ? app->media_artist_str : "";
	v2_draw_text_ellip(cr, title, tx, 92, t_max_w, "Sans Bold 18", fg[0], fg[1], fg[2], 1.0, 0);
	v2_draw_text_ellip(cr, artist, tx, 122, t_max_w, "Sans 13", mut[0], mut[1], mut[2], 0.92, 0);

	/* Wavy sine progress bar */
	double px0 = tx, px1 = (double)w - 220.0, py = 186.0;
	double pw = px1 - px0;
	if (pw > 60) {
		double prog = (app->media_len_sec > 1.0)
			? clamp_d(app->media_pos_sec / app->media_len_sec, 0.0, 1.0)
			: clamp_d(app->media_pos_sec / 240.0, 0.05, 0.95);
		cairo_new_path(cr);
		cairo_set_line_width(cr, 3.0);
		cairo_set_source_rgba(cr, mut[0], mut[1], mut[2], 0.35);
		cairo_move_to(cr, px0, py);
		cairo_line_to(cr, px1, py);
		cairo_stroke(cr);

		cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.98);
		cairo_new_path(cr);
		double stop_x = px0 + pw * prog;
		for (double x = px0; x <= stop_x; x += 2.0) {
			double wy = py + (app->media_playing ? sin((x - px0) * 0.16 - app->hub_wave_phase) * 4.5 : 0.0);
			if (x == px0) cairo_move_to(cr, x, wy);
			else cairo_line_to(cr, x, wy);
		}
		cairo_stroke(cr);
		cairo_new_path(cr);
		cairo_arc(cr, stop_x, py, 6.0, 0.0, 2.0 * M_PI);
		cairo_fill(cr);
	}

	/* Right: Lyrics / Player Source Status card */
	double lx = (double)w - 190.0;
	cairo_rounded_rect(cr, lx, 24, 168, (double)h - 48, 16.0);
	cairo_set_source_rgba(cr, m->surface_container_high[0], m->surface_container_high[1], m->surface_container_high[2], 0.72);
	cairo_fill(cr);
	v2_draw_text(cr, TR("播放源", "Source"), lx + 84, 52, "Sans Bold 12", mut[0], mut[1], mut[2], 0.9, 1);
	v2_draw_ring(cr, lx + 84, 130, 32, 4.0, app->media_playing ? 0.75 : 0.12, pri, mut);
	v2_draw_text(cr, app->media_playing ? TR("播放中", "Playing") : TR("已暂停", "Paused"),
		lx + 84, 188, "Sans Bold 12", fg[0], fg[1], fg[2], 0.95, 1);
	v2_draw_text(cr, app->media_player_name[0] ? app->media_player_name : "MPRIS",
		lx + 84, 214, "Sans 11", mut[0], mut[1], mut[2], 0.9, 1);
}

static void on_hub_perf_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	const struct m3_palette *m = &app->m3;
	const double *bg = m->surface_container;
	const double *fg = m->on_surface;
	const double *mut = m->on_surface_variant;
	const double *pri = m->primary;

	double gap = 10.0;
	double hw = ((double)w - gap) * 0.5;
	double top_h = 118.0;

	/* CPU Card */
	cairo_rounded_rect(cr, 0, 0, hw, top_h, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);
	v2_draw_ring(cr, 34, 38, 18, 3.5, app->cpu_pct / 100.0, pri, mut);
	v2_draw_text(cr, "CPU", 64, 30, "Sans Bold 14", fg[0], fg[1], fg[2], 1.0, 0);
	cairo_save(cr);
	cairo_rectangle(cr, 62, 38, hw - 146, 26);
	cairo_clip(cr);
	v2_draw_text(cr, app->cpu_model, 64, 50, "Sans 10", mut[0], mut[1], mut[2], 0.85, 0);
	cairo_restore(cr);
	char cbuf[32];
	snprintf(cbuf, sizeof(cbuf), app->has_temp ? "%.0f°C" : "--°C", app->temp_c);
	v2_draw_text(cr, cbuf, 22, 82, "JetBrainsMono Nerd Font Bold 11.5", fg[0], fg[1], fg[2], 0.95, 0);
	cairo_rounded_rect(cr, 22, 96, hw - 110, 6, 3);
	cairo_set_source_rgba(cr, mut[0], mut[1], mut[2], 0.25);
	cairo_fill(cr);
	cairo_rounded_rect(cr, 22, 96, (hw - 110) * clamp_d(app->cpu_pct / 100.0, 0.02, 1.0), 6, 3);
	cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.95);
	cairo_fill(cr);
	cairo_rounded_rect(cr, hw - 76, 32, 58, 54, 14);
	cairo_set_source_rgba(cr, m->surface_container_high[0], m->surface_container_high[1], m->surface_container_high[2], 0.95);
	cairo_fill(cr);
	snprintf(cbuf, sizeof(cbuf), "%.0f%%", app->cpu_pct);
	v2_draw_text(cr, cbuf, hw - 47, 59, "JetBrainsMono Nerd Font Bold 16", fg[0], fg[1], fg[2], 1.0, 1);

	/* GPU Card */
	double gx = hw + gap;
	cairo_rounded_rect(cr, gx, 0, hw, top_h, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);
	v2_draw_ring(cr, gx + 34, 38, 18, 3.5, app->gpu_pct / 100.0, pri, mut);
	v2_draw_text(cr, "GPU", gx + 64, 30, "Sans Bold 14", fg[0], fg[1], fg[2], 1.0, 0);
	v2_draw_text(cr, app->gpu_name, gx + 64, 50, "Sans 10", mut[0], mut[1], mut[2], 0.85, 0);
	cairo_rounded_rect(cr, gx + 22, 96, hw - 110, 6, 3);
	cairo_set_source_rgba(cr, mut[0], mut[1], mut[2], 0.25);
	cairo_fill(cr);
	cairo_rounded_rect(cr, gx + 22, 96, (hw - 110) * clamp_d(app->gpu_pct / 100.0, 0.02, 1.0), 6, 3);
	cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.95);
	cairo_fill(cr);
	cairo_rounded_rect(cr, gx + hw - 76, 32, 58, 54, 14);
	cairo_set_source_rgba(cr, m->surface_container_high[0], m->surface_container_high[1], m->surface_container_high[2], 0.95);
	cairo_fill(cr);
	snprintf(cbuf, sizeof(cbuf), "%.0f%%", app->gpu_pct);
	v2_draw_text(cr, cbuf, gx + hw - 47, 59, "JetBrainsMono Nerd Font Bold 16", fg[0], fg[1], fg[2], 1.0, 1);

	/* Bottom Row: Storage | Network Sparkline | Memory */
	double by = top_h + gap;
	double bh = (double)h - by;
	double sw = ((double)w - 2 * gap) * 0.30;
	double nw = ((double)w - 2 * gap) * 0.44;
	double mw = (double)w - 2 * gap - sw - nw;

	/* Storage */
	cairo_rounded_rect(cr, 0, by, sw, bh, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);
	v2_draw_ring(cr, 62, by + bh * 0.5, 42, 6.0, app->disk_pct / 100.0, pri, mut);
	snprintf(cbuf, sizeof(cbuf), "%.0f%%", app->disk_pct);
	v2_draw_text(cr, cbuf, 62, by + bh * 0.46, "JetBrainsMono Nerd Font Bold 15", fg[0], fg[1], fg[2], 1.0, 1);
	v2_draw_text(cr, "Used", 62, by + bh * 0.62, "Sans 9.5", mut[0], mut[1], mut[2], 0.9, 1);
	v2_draw_text(cr, TR("存储", "Storage"), 118, by + bh * 0.42, "Sans Bold 13", fg[0], fg[1], fg[2], 1.0, 0);
	snprintf(cbuf, sizeof(cbuf), "%.1f / %.1fG", app->disk_used_gb, app->disk_total_gb);
	v2_draw_text(cr, cbuf, 118, by + bh * 0.60, "JetBrainsMono Nerd Font 10.5", mut[0], mut[1], mut[2], 0.9, 0);

	/* Network Sparkline */
	double nx = sw + gap;
	cairo_rounded_rect(cr, nx, by, nw, bh, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);
	v2_draw_text(cr, TR("网络流量", "Network"), nx + 18, by + 22, "Sans Bold 13", fg[0], fg[1], fg[2], 1.0, 0);
	double mx = 64.0;
	for (int i = 0; i < 32; i++) if (app->net_rx_hist[i] > mx) mx = app->net_rx_hist[i];
	double sx0 = nx + 16, sxw = nw - 32, sy0 = by + 40, syh = bh * 0.36;
	cairo_new_path(cr);
	for (int i = 0; i < 32; i++) {
		double px = sx0 + (sxw * i) / 31.0;
		double py = sy0 + syh * (1.0 - clamp_d(app->net_rx_hist[i] / mx, 0.0, 1.0));
		if (i == 0) cairo_move_to(cr, px, py);
		else cairo_line_to(cr, px, py);
	}
	cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.95);
	cairo_set_line_width(cr, 2.0);
	cairo_stroke(cr);
	char nbuf[64];
	snprintf(nbuf, sizeof(nbuf), "↓ %.1f KB/s", app->net_rx_kbs);
	v2_draw_text(cr, nbuf, nx + 18, by + bh - 46, "JetBrainsMono Nerd Font 11", fg[0], fg[1], fg[2], 0.95, 0);
	snprintf(nbuf, sizeof(nbuf), "↑ %.1f KB/s", app->net_tx_kbs);
	v2_draw_text(cr, nbuf, nx + 18, by + bh - 26, "JetBrainsMono Nerd Font 11", mut[0], mut[1], mut[2], 0.95, 0);
	snprintf(nbuf, sizeof(nbuf), "↓%.1fG ↑%.1fG", app->net_total_rx_gb, app->net_total_tx_gb);
	v2_draw_text(cr, nbuf, nx + nw - 16, by + bh - 26, "JetBrainsMono Nerd Font 10", mut[0], mut[1], mut[2], 0.85, 2);

	/* Memory */
	double memx = nx + nw + gap;
	cairo_rounded_rect(cr, memx, by, mw, bh, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);
	v2_draw_text(cr, TR("内存", "Memory"), memx + mw * 0.5, by + 22, "Sans Bold 13", fg[0], fg[1], fg[2], 1.0, 1);
	v2_draw_ring(cr, memx + mw * 0.5, by + bh * 0.54, 42, 6.0, app->ram_pct / 100.0, pri, mut);
	snprintf(cbuf, sizeof(cbuf), "%.0f%%", app->ram_pct);
	v2_draw_text(cr, cbuf, memx + mw * 0.5, by + bh * 0.50, "JetBrainsMono Nerd Font Bold 15", fg[0], fg[1], fg[2], 1.0, 1);
	snprintf(cbuf, sizeof(cbuf), "%.1f / %.1fG", app->ram_gb, app->ram_total_gb);
	v2_draw_text(cr, cbuf, memx + mw * 0.5, by + bh - 20, "JetBrainsMono Nerd Font 10.5", mut[0], mut[1], mut[2], 0.92, 1);
}

static void on_hub_weather_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	const struct m3_palette *m = &app->m3;
	const double *bg = m->surface_container;
	const double *fg = m->on_surface;
	const double *mut = m->on_surface_variant;
	const double *pri = m->primary;

	cairo_rounded_rect(cr, 0, 0, (double)w, (double)h, 18.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);

	char buf[64];
	if (app->weather_loaded) snprintf(buf, sizeof(buf), "%d°C", app->weather_temp_c);
	else snprintf(buf, sizeof(buf), "--°C");
	v2_draw_text(cr, buf, 48, 72, "JetBrainsMono Nerd Font Bold 44", fg[0], fg[1], fg[2], 1.0, 0);
	v2_draw_text(cr, app->weather_city[0] ? app->weather_city : TR("当前位置", "Local Weather"),
		52, 118, "Sans Bold 14", fg[0], fg[1], fg[2], 0.95, 0);
	v2_draw_text(cr, app->weather_desc[0] ? app->weather_desc : TR("联网后自动获取天气", "Connect to load weather"),
		52, 144, "Sans 12", mut[0], mut[1], mut[2], 0.9, 0);

	/* 4 metric rings */
	const char *ml[4] = { TR("体感", "Feels"), TR("湿度", "Humid"), TR("风速", "Wind"), TR("降雨", "Rain") };
	char mv[4][24];
	snprintf(mv[0], 24, "%d°", app->weather_loaded ? app->weather_feels_c : 0);
	snprintf(mv[1], 24, "%d%%", app->weather_loaded ? app->weather_humid : 0);
	snprintf(mv[2], 24, "%dkm/h", app->weather_loaded ? app->weather_wind_kmh : 0);
	snprintf(mv[3], 24, "%d%%", app->weather_loaded ? app->weather_rain_pct : 0);
	double mf[4] = { 0.55, app->weather_humid / 100.0, clamp_d(app->weather_wind_kmh / 50.0, 0, 1), app->weather_rain_pct / 100.0 };
	for (int i = 0; i < 4; i++) {
		double cx = (double)w - 310.0 + i * 76.0;
		v2_draw_ring(cr, cx, 88, 26, 4.5, app->weather_loaded ? mf[i] : 0.2, pri, mut);
		v2_draw_text(cr, mv[i], cx, 88, "JetBrainsMono Nerd Font Bold 10", fg[0], fg[1], fg[2], 1.0, 1);
		v2_draw_text(cr, ml[i], cx, 130, "Sans 11", mut[0], mut[1], mut[2], 0.9, 1);
	}

	/* 8-hour strip */
	double sx = 24, sw = ((double)w - 48 - 7 * 8) / 8.0, sy = 192, sh = (double)h - 216;
	for (int i = 0; i < 8; i++) {
		double bx = sx + i * (sw + 8);
		cairo_rounded_rect(cr, bx, sy, sw, sh, 14.0);
		cairo_set_source_rgba(cr, m->surface_container_high[0], m->surface_container_high[1], m->surface_container_high[2], 0.72);
		cairo_fill(cr);
		v2_draw_text(cr, app->weather_hourly_lbl[i][0] ? app->weather_hourly_lbl[i] : "--:00",
			bx + sw * 0.5, sy + 24, "JetBrainsMono Nerd Font 10.5", mut[0], mut[1], mut[2], 0.9, 1);
		snprintf(buf, sizeof(buf), "%d°", app->weather_loaded ? app->weather_hourly_t[i] : 0);
		v2_draw_text(cr, buf, bx + sw * 0.5, sy + sh * 0.62, "JetBrainsMono Nerd Font Bold 15", fg[0], fg[1], fg[2], 1.0, 1);
	}
}

static void on_hub_audio_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	show_island(app, ISLAND_AUDIO, app->notch_btn);
}

static void on_hub_connect_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	show_island(app, ISLAND_NETWORK, GTK_WIDGET(btn));
}

static void on_hub_windows_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	show_island(app, ISLAND_WINDOWS, GTK_WIDGET(btn));
}

static void on_hub_wallpaper_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	show_island(app, ISLAND_WALLPAPER, GTK_WIDGET(btn));
}

static void on_hub_settings_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	show_island(app, ISLAND_HOME, GTK_WIDGET(btn));
}

static void on_hub_power_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	show_island(app, ISLAND_POWER, GTK_WIDGET(btn));
}

static GtkWidget *build_single_hub_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_vexpand(page, TRUE);

	GtkWidget *tabs_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(tabs_row, "hub-tabs-bar");
	app->hub_inner_tabs_row = tabs_row;
	gtk_widget_set_visible(tabs_row, FALSE);

	GtkWidget *tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_set_homogeneous(GTK_BOX(tabs), TRUE);
	gtk_widget_set_hexpand(tabs, TRUE);
	const char *tlbls[4] = {
		TR("仪表盘", "Dashboard"),
		TR("媒体", "Media"),
		TR("性能", "Performance"),
		TR("天气", "Weather"),
	};
	for (int i = 0; i < 4; i++) {
		GtkWidget *b = gtk_button_new_with_label(tlbls[i]);
		gtk_widget_add_css_class(b, "hub-tab-btn");
		if (i == 0) gtk_widget_add_css_class(b, "hub-tab-active");
		g_object_set_data(G_OBJECT(b), "hub-tab", GINT_TO_POINTER(i));
		g_signal_connect(b, "clicked", G_CALLBACK(on_hub_tab_clicked), app);
		app->hub_tab_btns[i] = b;
		gtk_box_append(GTK_BOX(tabs), b);
	}

	GtkWidget *win_b = gtk_button_new();
	gtk_widget_add_css_class(win_b, "hub-tab-btn");
	gtk_widget_set_tooltip_text(win_b, TR("窗口管理", "Windows"));
	gtk_button_set_child(GTK_BUTTON(win_b),
		make_vector_icon(app, NULL, SVG_WINDOWS, 16, ICON_ON_SURFACE));
	g_signal_connect(win_b, "clicked", G_CALLBACK(on_hub_windows_clicked), app);

	GtkWidget *wp_b = gtk_button_new();
	gtk_widget_add_css_class(wp_b, "hub-tab-btn");
	gtk_widget_set_tooltip_text(wp_b, TR("壁纸", "Wallpaper"));
	gtk_button_set_child(GTK_BUTTON(wp_b),
		make_vector_icon(app, NULL, SVG_WP_BOLD, 16, ICON_ON_SURFACE));
	g_signal_connect(wp_b, "clicked", G_CALLBACK(on_hub_wallpaper_clicked), app);

	GtkWidget *set_b = gtk_button_new();
	gtk_widget_add_css_class(set_b, "hub-tab-btn");
	gtk_button_set_child(GTK_BUTTON(set_b),
		make_vector_icon(app, NULL, SVG_CONTROL_CENTER, 16, ICON_ON_SURFACE));
	g_signal_connect(set_b, "clicked", G_CALLBACK(on_hub_settings_clicked), app);

	GtkWidget *pwr_b = gtk_button_new();
	gtk_widget_add_css_class(pwr_b, "hub-tab-btn");
	gtk_button_set_child(GTK_BUTTON(pwr_b),
		make_vector_icon(app, NULL, SVG_PWR_BOLD, 16, ICON_ON_SURFACE));
	g_signal_connect(pwr_b, "clicked", G_CALLBACK(on_hub_power_clicked), app);

	gtk_box_append(GTK_BOX(tabs_row), tabs);
	gtk_box_append(GTK_BOX(tabs_row), win_b);
	gtk_box_append(GTK_BOX(tabs_row), wp_b);
	gtk_box_append(GTK_BOX(tabs_row), set_b);
	gtk_box_append(GTK_BOX(tabs_row), pwr_b);

	app->hub_stack = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(app->hub_stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(app->hub_stack), 95);
	gtk_widget_set_hexpand(app->hub_stack, TRUE);
	gtk_widget_set_vexpand(app->hub_stack, TRUE);

	/* Tab 0: Dashboard */
	GtkWidget *dash_ov = gtk_overlay_new();
	app->hub_dash_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->hub_dash_area, TRUE);
	gtk_widget_set_vexpand(app->hub_dash_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->hub_dash_area), on_hub_dash_draw, app, NULL);
	gtk_overlay_set_child(GTK_OVERLAY(dash_ov), app->hub_dash_area);
	GtkWidget *d_ctrls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_halign(d_ctrls, GTK_ALIGN_END);
	gtk_widget_set_valign(d_ctrls, GTK_ALIGN_END);
	gtk_widget_set_margin_end(d_ctrls, 38);
	gtk_widget_set_margin_bottom(d_ctrls, 36);
	GtkWidget *dp = gtk_button_new_with_label("⏮");
	GtkWidget *dpp = gtk_button_new_with_label("⏯");
	GtkWidget *dn = gtk_button_new_with_label("⏭");
	gtk_widget_add_css_class(dp, "di-chip");
	gtk_widget_add_css_class(dpp, "di-chip");
	gtk_widget_add_css_class(dpp, "di-chip-active");
	gtk_widget_add_css_class(dn, "di-chip");
	g_signal_connect(dp, "clicked", G_CALLBACK(on_media_prev_clicked), app);
	g_signal_connect(dpp, "clicked", G_CALLBACK(on_media_playpause_clicked), app);
	g_signal_connect(dn, "clicked", G_CALLBACK(on_media_next_clicked), app);
	gtk_box_append(GTK_BOX(d_ctrls), dp);
	gtk_box_append(GTK_BOX(d_ctrls), dpp);
	gtk_box_append(GTK_BOX(d_ctrls), dn);
	gtk_overlay_add_overlay(GTK_OVERLAY(dash_ov), d_ctrls);
	gtk_stack_add_named(GTK_STACK(app->hub_stack), dash_ov, "dash");

	/* Tab 1: Media */
	GtkWidget *med_ov = gtk_overlay_new();
	app->hub_media_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->hub_media_area, TRUE);
	gtk_widget_set_vexpand(app->hub_media_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->hub_media_area), on_hub_media_draw, app, NULL);
	gtk_overlay_set_child(GTK_OVERLAY(med_ov), app->hub_media_area);
	GtkWidget *m_ctrls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_set_halign(m_ctrls, GTK_ALIGN_START);
	gtk_widget_set_valign(m_ctrls, GTK_ALIGN_END);
	gtk_widget_set_margin_start(m_ctrls, 266);
	gtk_widget_set_margin_bottom(m_ctrls, 64);
	GtkWidget *mp = gtk_button_new_with_label("⏮");
	GtkWidget *mpp = gtk_button_new_with_label("⏯");
	GtkWidget *mn = gtk_button_new_with_label("⏭");
	gtk_widget_add_css_class(mp, "di-chip");
	gtk_widget_add_css_class(mpp, "di-chip");
	gtk_widget_add_css_class(mpp, "di-chip-active");
	gtk_widget_add_css_class(mn, "di-chip");
	gtk_widget_set_size_request(mpp, 64, 34);
	g_signal_connect(mp, "clicked", G_CALLBACK(on_media_prev_clicked), app);
	g_signal_connect(mpp, "clicked", G_CALLBACK(on_media_playpause_clicked), app);
	g_signal_connect(mn, "clicked", G_CALLBACK(on_media_next_clicked), app);
	gtk_box_append(GTK_BOX(m_ctrls), mp);
	gtk_box_append(GTK_BOX(m_ctrls), mpp);
	gtk_box_append(GTK_BOX(m_ctrls), mn);
	gtk_overlay_add_overlay(GTK_OVERLAY(med_ov), m_ctrls);
	gtk_stack_add_named(GTK_STACK(app->hub_stack), med_ov, "media");

	/* Tab 2: Performance */
	app->hub_perf_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->hub_perf_area, TRUE);
	gtk_widget_set_vexpand(app->hub_perf_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->hub_perf_area), on_hub_perf_draw, app, NULL);
	gtk_stack_add_named(GTK_STACK(app->hub_stack), app->hub_perf_area, "perf");

	/* Tab 3: Weather */
	GtkWidget *w_ov = gtk_overlay_new();
	app->hub_weather_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->hub_weather_area, TRUE);
	gtk_widget_set_vexpand(app->hub_weather_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->hub_weather_area), on_hub_weather_draw, app, NULL);
	gtk_overlay_set_child(GTK_OVERLAY(w_ov), app->hub_weather_area);
	gtk_stack_add_named(GTK_STACK(app->hub_stack), w_ov, "weather");

	gtk_box_append(GTK_BOX(page), tabs_row);
	gtk_box_append(GTK_BOX(page), app->hub_stack);
	return page;
}

/* --- Feature 3: Refined Hand-Drawn Vector Radial Node Wi-Fi & Bluetooth Hub --- */
static void v2_draw_glyph_wifi(cairo_t *cr, double cx, double cy, double s,
		double r, double g, double b, double a) {
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_set_line_width(cr, fmax(1.6, s * 0.12));
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	double oy = cy + s * 0.30;
	for (int k = 1; k <= 3; k++) {
		double rr = s * (0.28 * k);
		cairo_new_path(cr);
		cairo_arc(cr, cx, oy, rr, -M_PI * 0.78, -M_PI * 0.22);
		cairo_stroke(cr);
	}
	cairo_new_path(cr);
	cairo_arc(cr, cx, oy, s * 0.10, 0.0, 2.0 * M_PI);
	cairo_fill(cr);
}

static void v2_draw_glyph_bt(cairo_t *cr, double cx, double cy, double s,
		double r, double g, double b, double a) {
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_set_line_width(cr, fmax(1.6, s * 0.12));
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_new_path(cr);
	cairo_move_to(cr, cx - s * 0.32, cy - s * 0.24);
	cairo_line_to(cr, cx + s * 0.32, cy + s * 0.28);
	cairo_line_to(cr, cx, cy + s * 0.56);
	cairo_line_to(cr, cx, cy - s * 0.56);
	cairo_line_to(cr, cx + s * 0.32, cy - s * 0.28);
	cairo_line_to(cr, cx - s * 0.32, cy + s * 0.24);
	cairo_stroke(cr);
}

static void v2_draw_node_icon(cairo_t *cr, int kind, double cx, double cy,
		const double *col) {
	cairo_set_source_rgba(cr, col[0], col[1], col[2], 0.90);
	cairo_set_line_width(cr, 1.45);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_new_path(cr);
	switch (kind) {
	case 0: /* Wave/Band */
		cairo_move_to(cr, cx - 6, cy);
		cairo_line_to(cr, cx - 3, cy - 4);
		cairo_line_to(cr, cx, cy + 4);
		cairo_line_to(cr, cx + 3, cy - 3);
		cairo_line_to(cr, cx + 6, cy);
		cairo_stroke(cr);
		break;
	case 1: /* Globe/IP */
		cairo_arc(cr, cx, cy, 5.5, 0.0, 2.0 * M_PI);
		cairo_stroke(cr);
		cairo_new_path(cr);
		cairo_move_to(cr, cx - 5.5, cy);
		cairo_line_to(cr, cx + 5.5, cy);
		cairo_move_to(cr, cx, cy - 5.5);
		cairo_line_to(cr, cx, cy + 5.5);
		cairo_stroke(cr);
		break;
	case 2: /* Signal bars */
		for (int i = 0; i < 3; i++) {
			double bx = cx - 4.5 + i * 4.5;
			double bh = 3.5 + i * 3.0;
			cairo_move_to(cr, bx, cy + 5.0);
			cairo_line_to(cr, bx, cy + 5.0 - bh);
		}
		cairo_stroke(cr);
		break;
	case 3: /* Shield/Lock */
		cairo_rounded_rect(cr, cx - 4.5, cy - 1.0, 9.0, 6.5, 1.5);
		cairo_stroke(cr);
		cairo_new_path(cr);
		cairo_arc(cr, cx, cy - 1.0, 2.8, M_PI, 0.0);
		cairo_stroke(cr);
		break;
	case 4: /* Search lens */
		cairo_arc(cr, cx - 1.2, cy - 1.2, 4.2, 0.0, 2.0 * M_PI);
		cairo_stroke(cr);
		cairo_new_path(cr);
		cairo_move_to(cr, cx + 1.8, cy + 1.8);
		cairo_line_to(cr, cx + 5.2, cy + 5.2);
		cairo_stroke(cr);
		break;
	case 5: /* Chip/MAC */
		cairo_rounded_rect(cr, cx - 4.5, cy - 4.5, 9.0, 9.0, 2.0);
		cairo_stroke(cr);
		cairo_new_path(cr);
		cairo_arc(cr, cx, cy, 1.8, 0.0, 2.0 * M_PI);
		cairo_fill(cr);
		break;
	case 6: /* Battery */
		cairo_rounded_rect(cr, cx - 6.0, cy - 3.5, 10.5, 7.0, 1.5);
		cairo_stroke(cr);
		cairo_new_path(cr);
		cairo_move_to(cr, cx + 5.5, cy - 1.5);
		cairo_line_to(cr, cx + 5.5, cy + 1.5);
		cairo_stroke(cr);
		break;
	default: /* Audio Headphones */
		cairo_arc(cr, cx, cy + 0.5, 4.8, M_PI, 0.0);
		cairo_stroke(cr);
		cairo_rounded_rect(cr, cx - 6.0, cy + 0.5, 2.6, 5.0, 1.2);
		cairo_fill(cr);
		cairo_rounded_rect(cr, cx + 3.4, cy + 0.5, 2.6, 5.0, 1.2);
		cairo_fill(cr);
		break;
	}
}

static void v2_draw_float_node(cairo_t *cr, double cx, double cy, double r_core,
		double nx, double ny, bool draw_link, int icon_kind, const char *title, const char *sub,
		const double *fg, const double *mut, const double *card_bg, const double *accent) {
	double cw = 166.0, ch = 50.0;
	double bx = nx - cw * 0.5;
	double by = ny - ch * 0.5;

	(void)cx; (void)cy; (void)r_core; (void)draw_link;

	/* Crisp subtle 2px shadow underneath card */
	cairo_rounded_rect(cr, bx, by + 2.0, cw, ch, 14.0);
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.07);
	cairo_fill(cr);

	/* Card body with subtle 1px border */
	cairo_rounded_rect(cr, bx, by, cw, ch, 14.0);
	cairo_set_source_rgba(cr, card_bg[0], card_bg[1], card_bg[2], 0.96);
	cairo_fill_preserve(cr);
	cairo_set_source_rgba(cr, fg[0], fg[1], fg[2], 0.12);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	/* Mini icon badge */
	cairo_rounded_rect(cr, bx + 10.0, by + 11.0, 28.0, 28.0, 9.0);
	cairo_set_source_rgba(cr, accent[0], accent[1], accent[2], 0.14);
	cairo_fill(cr);
	v2_draw_node_icon(cr, icon_kind, bx + 24.0, by + 25.0, accent);

	v2_draw_text_ellip(cr, title, bx + 46.0, by + 18.0, cw - 54.0,
		"JetBrainsMono Nerd Font Bold 10.8", fg[0], fg[1], fg[2], 0.98, 0);
	v2_draw_text_ellip(cr, sub, bx + 46.0, by + 34.0, cw - 54.0,
		"Sans 9.8", mut[0], mut[1], mut[2], 0.85, 0);
}

static void v2_draw_organic_ring(cairo_t *cr, double cx, double cy,
		double base_r, double amp1, double amp2, int n1, int n2, double phase,
		double r, double g, double b, double a, double lw, bool fill) {
	const int steps = 96;
	cairo_new_path(cr);
	for (int i = 0; i <= steps; i++) {
		double th = ((double)i / (double)steps) * 2.0 * M_PI;
		double rr = base_r
			+ amp1 * sin(n1 * th + phase)
			+ amp2 * cos(n2 * th - phase * 0.65);
		double px = cx + cos(th) * rr;
		double py = cy + sin(th) * rr;
		if (i == 0) cairo_move_to(cr, px, py);
		else cairo_line_to(cr, px, py);
	}
	cairo_close_path(cr);
	cairo_set_source_rgba(cr, r, g, b, a);
	if (fill) {
		cairo_fill(cr);
	} else {
		cairo_set_line_width(cr, lw);
		cairo_stroke(cr);
	}
}

static gboolean on_conn_float_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data) {
	(void)clock;
	struct bar_app *app = data;
	if (!app || app->island_phase == ANIM_HIDDEN ||
			(app->island_page != ISLAND_NETWORK && app->island_page != ISLAND_BLUETOOTH)) {
		if (app) {
			if (widget == app->conn_wifi_hub_area) app->conn_wifi_tick_id = 0;
			else if (widget == app->conn_bt_hub_area) app->conn_bt_tick_id = 0;
		}
		return G_SOURCE_REMOVE;
	}
	gtk_widget_queue_draw(widget);
	return G_SOURCE_CONTINUE;
}

static void draw_radial_conn_hub(cairo_t *cr, int w, int h, struct bar_app *app, bool is_bt) {
	const struct m3_palette *m = &app->m3;
	double cx = (double)w * 0.5, cy = (double)h * 0.5;
	double r_core = 62.0;
	double ph = ((double)g_get_monotonic_time() / 1e6) * 0.65;
	double accent[3];
	if (is_bt) {
		accent[0] = m->tertiary[0]; accent[1] = m->tertiary[1]; accent[2] = m->tertiary[2];
	} else {
		accent[0] = m->primary[0]; accent[1] = m->primary[1]; accent[2] = m->primary[2];
	}
	bool is_conn = is_bt
		? (app->bt_connected && app->bt_dev_cur[0] != '\0')
		: (app->wifi_ssid_cur[0] != '\0');

	/* Slowly orbiting organic irregular rings */
	v2_draw_organic_ring(cr, cx, cy, r_core + 14.0, 4.5, 2.5, 3, 5, ph * 1.15,
		accent[0], accent[1], accent[2], 0.16, 1.0, true);
	v2_draw_organic_ring(cr, cx, cy, r_core + 44.0, 6.0, 3.5, 3, 4, -ph * 0.85,
		accent[0], accent[1], accent[2], 0.14, 1.3, false);
	v2_draw_organic_ring(cr, cx, cy, r_core + 92.0, 8.5, 4.5, 2, 5, ph * 0.55,
		m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.08, 1.1, false);

	/* Soft radial glow behind center node */
	cairo_pattern_t *glow = cairo_pattern_create_radial(cx, cy, r_core * 0.6, cx, cy, r_core * 2.1);
	cairo_pattern_add_color_stop_rgba(glow, 0.0, accent[0], accent[1], accent[2], 0.20);
	cairo_pattern_add_color_stop_rgba(glow, 1.0, accent[0], accent[1], accent[2], 0.0);
	cairo_set_source(cr, glow);
	cairo_new_path(cr);
	cairo_arc(cr, cx, cy, r_core * 2.1, 0.0, 2.0 * M_PI);
	cairo_fill(cr);
	cairo_pattern_destroy(glow);

	double rot = is_bt ? app->bt_orbit.angle : app->wifi_orbit.angle;
	double rc = cos(rot), rs = sin(rot);
	if (!is_bt) {
		const char *band = app->wifi_band[0] ? app->wifi_band : "2.4 / 5 GHz";
		const char *ip = app->wifi_ip[0] ? app->wifi_ip : "--";
		const char *sec = app->wifi_sec[0] ? app->wifi_sec : "WPA2/3";
		char sig[24];
		snprintf(sig, sizeof(sig), "%d%%", app->wifi_sig > 0 ? app->wifi_sig : 0);
		const double rx_e = 196.0, ry_e = 124.0;
		const double bx[5] = { -196.0, -196.0,  196.0,  196.0,   0.0 };
		const double by[5] = {  -60.0,   56.0,  -60.0,   56.0, 124.0 };
		double nx[5], ny[5];
		for (int i = 0; i < 5; i++) {
			double ux = bx[i] / rx_e, uy = by[i] / ry_e;
			nx[i] = cx + (ux * rc - uy * rs) * rx_e;
			ny[i] = cy + (ux * rs + uy * rc) * ry_e;
		}
		v2_draw_float_node(cr, cx, cy, r_core, nx[0], ny[0], is_conn, 0, band, TR("频段", "Band"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
		v2_draw_float_node(cr, cx, cy, r_core, nx[1], ny[1], is_conn, 1, ip, TR("IP 地址", "IP Address"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
		v2_draw_float_node(cr, cx, cy, r_core, nx[2], ny[2], is_conn, 4, TR("扫描网络", "Scan Wi-Fi"), TR("右上角切换列表", "Open List"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
		v2_draw_float_node(cr, cx, cy, r_core, nx[3], ny[3], is_conn, 2, sig, TR("信号强度", "Signal"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
		v2_draw_float_node(cr, cx, cy, r_core, nx[4], ny[4], is_conn, 3, sec, TR("安全协议", "Security"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
	} else {
		const char *mac = app->bt_mac[0] ? app->bt_mac : "--:--:--:--";
		const char *bat = app->bt_bat_str[0] ? app->bt_bat_str : "--%";
		const char *prof = app->bt_profile[0] ? app->bt_profile : "A2DP";
		const double rx_e = 198.0, ry_e = 118.0;
		const double bx[4] = {    0.0, -198.0,  198.0,   0.0 };
		const double by[4] = { -118.0,    0.0,    0.0, 118.0 };
		double nx[4], ny[4];
		for (int i = 0; i < 4; i++) {
			double ux = bx[i] / rx_e, uy = by[i] / ry_e;
			nx[i] = cx + (ux * rc - uy * rs) * rx_e;
			ny[i] = cy + (ux * rs + uy * rc) * ry_e;
		}
		v2_draw_float_node(cr, cx, cy, r_core, nx[0], ny[0], is_conn, 4, TR("扫描设备", "Scan Devices"), TR("右上角切换列表", "Open List"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
		v2_draw_float_node(cr, cx, cy, r_core, nx[1], ny[1], is_conn, 5, mac, TR("MAC 地址", "MAC Address"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
		v2_draw_float_node(cr, cx, cy, r_core, nx[2], ny[2], is_conn, 6, bat, TR("电量", "Battery"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
		v2_draw_float_node(cr, cx, cy, r_core, nx[3], ny[3], is_conn, 7, prof, TR("音频配置", "Audio Profile"), m->on_surface, m->on_surface_variant, m->surface_container, accent);
	}

	/* Core translucent halo + crisp main circle */
	cairo_new_path(cr);
	cairo_set_source_rgba(cr, accent[0], accent[1], accent[2], 0.18);
	cairo_arc(cr, cx, cy, r_core + 12.0, 0.0, 2.0 * M_PI);
	cairo_fill(cr);

	cairo_new_path(cr);
	cairo_set_source_rgba(cr, accent[0], accent[1], accent[2], 0.96);
	cairo_arc(cr, cx, cy, r_core, 0.0, 2.0 * M_PI);
	cairo_fill_preserve(cr);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.25);
	cairo_set_line_width(cr, 1.4);
	cairo_stroke(cr);

	const char *core_name = is_bt
		? (app->bt_dev_cur[0] ? app->bt_dev_cur : TR("蓝牙", "Bluetooth"))
		: (app->wifi_ssid_cur[0] ? app->wifi_ssid_cur : "Wi-Fi");
	double text_lum = 0.299 * accent[0] + 0.587 * accent[1] + 0.114 * accent[2];
	double tr = (text_lum > 0.56) ? 0.09 : 0.98;
	if (is_bt) v2_draw_glyph_bt(cr, cx, cy - 20.0, 20.0, tr, tr, tr, 0.98);
	else v2_draw_glyph_wifi(cr, cx, cy - 18.0, 20.0, tr, tr, tr, 0.98);
	v2_draw_text_ellip(cr, core_name, cx, cy + 12.0, r_core * 1.72, "Sans Bold 11.5", tr, tr, tr, 0.98, 1);
	v2_draw_text(cr, is_conn ? TR("已连接", "Connected") : TR("未连接", "Disconnected"),
		cx, cy + 30.0, "Sans 9.5", tr, tr, tr, 0.80, 1);
}

static void on_radial_wifi_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	draw_radial_conn_hub(cr, w, h, data, false);
}

static void on_radial_bt_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	draw_radial_conn_hub(cr, w, h, data, true);
}

static void on_conn_toggle_wifi_list(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	app->conn_wifi_list_mode = !app->conn_wifi_list_mode;
	if (app->conn_wifi_mode_stack) {
		gtk_stack_set_visible_child_name(GTK_STACK(app->conn_wifi_mode_stack),
			app->conn_wifi_list_mode ? "list" : "hub");
	}
	if (app->conn_wifi_list_mode) refresh_network_bt_page(app, true);
}

static void on_conn_toggle_bt_list(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	app->conn_bt_list_mode = !app->conn_bt_list_mode;
	if (app->conn_bt_mode_stack) {
		gtk_stack_set_visible_child_name(GTK_STACK(app->conn_bt_mode_stack),
			app->conn_bt_list_mode ? "list" : "hub");
	}
	if (app->conn_bt_list_mode) on_bt_scan_clicked(NULL, app);
}

static void on_conn_pwr_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	const char *page = app->conn_sub_stack ? gtk_stack_get_visible_child_name(GTK_STACK(app->conn_sub_stack)) : "wifi";
	if (page && strcmp(page, "bt") == 0) {
		if (app->bt_sw) gtk_switch_set_active(GTK_SWITCH(app->bt_sw), !gtk_switch_get_active(GTK_SWITCH(app->bt_sw)));
	} else {
		if (app->net_wifi_sw) gtk_switch_set_active(GTK_SWITCH(app->net_wifi_sw), !gtk_switch_get_active(GTK_SWITCH(app->net_wifi_sw)));
	}
}

/* --- Feature 4: Style-2 Clock Dashboard + App Usage Chart + Visual Display Settings --- */
static double orbit_wrap_delta(double d) {
	while (d > M_PI) d -= 2.0 * M_PI;
	while (d < -M_PI) d += 2.0 * M_PI;
	return d;
}

static gboolean orbit_inertia_tick_common(GtkWidget *w, GdkFrameClock *clock,
		double *angle, double *vel, bool *dragging, guint *tick_id, gint64 *last_us) {
	if (*dragging || !gtk_widget_get_mapped(w) || fabs(*vel) < 0.015) {
		*vel = 0.0;
		*tick_id = 0;
		*last_us = 0;
		return G_SOURCE_REMOVE;
	}
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	double dt = (*last_us > 0) ? ((double)(now_us - *last_us) / 1e6) : 0.016;
	if (dt < 0.0 || dt > 0.05) dt = 0.016;
	*last_us = now_us;
	*angle += (*vel) * dt;
	*vel *= exp(-dt * 3.8);
	gtk_widget_queue_draw(w);
	return G_SOURCE_CONTINUE;
}

#define DEFINE_ORBIT_HANDLERS(PREFIX, FIELD, WIDGET_EXPR, GATE_EXPR, CX_EXPR, CY_EXPR, HIT_OK_EXPR) \
static gboolean on_##PREFIX##_inertia_tick(GtkWidget *w, GdkFrameClock *c, gpointer data) { \
	struct bar_app *app = data; \
	if (!app) return G_SOURCE_REMOVE; \
	return orbit_inertia_tick_common(w, c, &app->FIELD.angle, &app->FIELD.vel, \
		&app->FIELD.dragging, &app->FIELD.inertia_tick_id, &app->FIELD.last_tick_us); \
} \
static void on_##PREFIX##_orbit_drag_begin(GtkGestureDrag *g, double x, double y, gpointer data) { \
	(void)g; \
	struct bar_app *app = data; \
	if (!app || !(GATE_EXPR)) return; \
	GtkWidget *wid = (WIDGET_EXPR); \
	if (!wid) return; \
	int w = gtk_widget_get_width(wid); \
	int h = gtk_widget_get_height(wid); \
	(void)w; (void)h; \
	if (!(HIT_OK_EXPR)) { app->FIELD.dragging = false; return; } \
	double cx = (CX_EXPR), cy = (CY_EXPR); \
	app->FIELD.drag_start_x = x; \
	app->FIELD.drag_start_y = y; \
	app->FIELD.drag_last_ang = atan2(y - cy, x - cx); \
	app->FIELD.drag_last_us = g_get_monotonic_time(); \
	app->FIELD.vel = 0.0; \
	app->FIELD.dragging = true; \
} \
static void on_##PREFIX##_orbit_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer data) { \
	(void)g; \
	struct bar_app *app = data; \
	if (!app || !app->FIELD.dragging) return; \
	GtkWidget *wid = (WIDGET_EXPR); \
	if (!wid) return; \
	int w = gtk_widget_get_width(wid); \
	int h = gtk_widget_get_height(wid); \
	(void)w; (void)h; \
	double cx = (CX_EXPR), cy = (CY_EXPR); \
	double ang = atan2(app->FIELD.drag_start_y + oy - cy, app->FIELD.drag_start_x + ox - cx); \
	double d_ang = orbit_wrap_delta(ang - app->FIELD.drag_last_ang); \
	gint64 now_us = g_get_monotonic_time(); \
	double dt = (app->FIELD.drag_last_us > 0) ? ((double)(now_us - app->FIELD.drag_last_us) / 1e6) : 0.0; \
	app->FIELD.angle += d_ang; \
	if (dt > 0.001 && dt < 0.2) { \
		double iv = clamp_d(d_ang / dt, -12.0, 12.0); \
		app->FIELD.vel = app->FIELD.vel * 0.45 + iv * 0.55; \
	} \
	app->FIELD.drag_last_ang = ang; \
	app->FIELD.drag_last_us = now_us; \
	gtk_widget_queue_draw(wid); \
} \
static void on_##PREFIX##_orbit_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer data) { \
	(void)g; (void)ox; (void)oy; \
	struct bar_app *app = data; \
	if (!app || !app->FIELD.dragging) return; \
	app->FIELD.dragging = false; \
	gint64 now_us = g_get_monotonic_time(); \
	if (now_us - app->FIELD.drag_last_us > 120000) app->FIELD.vel = 0.0; \
	GtkWidget *wid = (WIDGET_EXPR); \
	if (wid && fabs(app->FIELD.vel) > 0.06 && app->FIELD.inertia_tick_id == 0) { \
		app->FIELD.last_tick_us = 0; \
		app->FIELD.inertia_tick_id = gtk_widget_add_tick_callback(wid, on_##PREFIX##_inertia_tick, app, NULL); \
	} \
} \
static gboolean on_##PREFIX##_orbit_scroll(GtkEventControllerScroll *ctrl, double dx, double dy, gpointer data) { \
	(void)ctrl; (void)dx; \
	struct bar_app *app = data; \
	if (!app || !(GATE_EXPR)) return FALSE; \
	GtkWidget *wid = (WIDGET_EXPR); \
	if (!wid) return FALSE; \
	app->FIELD.vel = clamp_d(app->FIELD.vel + dy * 2.2, -12.0, 12.0); \
	if (app->FIELD.inertia_tick_id == 0) { \
		app->FIELD.last_tick_us = 0; \
		app->FIELD.inertia_tick_id = gtk_widget_add_tick_callback(wid, on_##PREFIX##_inertia_tick, app, NULL); \
	} \
	return TRUE; \
}

DEFINE_ORBIT_HANDLERS(clock, clk_orbit, app->clock_tank_area, (app->bar_style == 2),
	(216.0 + ((double)w - 216.0 - 200.0) * 0.5), ((double)h * 0.5),
	(x >= 216.0 && x <= (double)w - 190.0))

DEFINE_ORBIT_HANDLERS(wifi, wifi_orbit, app->conn_wifi_hub_area, true,
	((double)w * 0.5), ((double)h * 0.5), true)

DEFINE_ORBIT_HANDLERS(bt, bt_orbit, app->conn_bt_hub_area, true,
	((double)w * 0.5), ((double)h * 0.5), true)

static void on_style2_clock_draw(cairo_t *cr, int w, int h, struct bar_app *app) {
	const struct m3_palette *m = &app->m3;
	const double *bg = m->surface_container;
	const double *fg = m->on_surface;
	const double *mut = m->on_surface_variant;
	const double *pri = m->primary;

	time_t now = time(NULL);
	struct tm tm_n;
	localtime_r(&now, &tm_n);

	/* Left: Month Calendar Card */
	double cal_w = 216.0;
	cairo_rounded_rect(cr, 0, 0, cal_w, (double)h, 16.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.90);
	cairo_fill(cr);
	int yr = (app->cal_year > 0) ? app->cal_year : (tm_n.tm_year + 1900);
	int mo = (app->cal_year > 0) ? app->cal_month : tm_n.tm_mon;
	char mbuf[32];
	if (is_zh_locale()) {
		snprintf(mbuf, sizeof(mbuf), "%d · %02d月", yr, mo + 1);
	} else {
		static const char *en_mons[12] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
		snprintf(mbuf, sizeof(mbuf), "%s %d", en_mons[mo % 12], yr);
	}
	v2_draw_text(cr, mbuf, 16, 22, "Sans Bold 13", fg[0], fg[1], fg[2], 1.0, 0);
	static const char *zh_dows[7] = {"一","二","三","四","五","六","日"};
	static const char *en_dows[7] = {"Mo","Tu","We","Th","Fr","Sa","Su"};
	const char *const *dows = is_zh_locale() ? zh_dows : en_dows;
	double cw = (cal_w - 24.0) / 7.0;
	for (int d = 0; d < 7; d++) {
		v2_draw_text(cr, dows[d], 12.0 + cw * (d + 0.5), 50, "Sans 10", mut[0], mut[1], mut[2], 0.85, 1);
	}
	struct tm first = { .tm_year = yr - 1900, .tm_mon = mo, .tm_mday = 1 };
	mktime(&first);
	int start_col = (first.tm_wday + 6) % 7;
	int mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
	if ((yr % 4 == 0 && yr % 100 != 0) || yr % 400 == 0) mdays[1] = 29;
	for (int d = 1; d <= mdays[mo]; d++) {
		int pos = start_col + d - 1;
		int col = pos % 7, row = pos / 7;
		double cx = 12.0 + cw * (col + 0.5);
		double cy = 78.0 + row * 34.0;
		bool is_today = (yr == tm_n.tm_year + 1900 && mo == tm_n.tm_mon && d == tm_n.tm_mday);
		if (is_today) {
			cairo_rounded_rect(cr, cx - 12, cy - 12, 24, 24, 8);
			cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.92);
			cairo_fill(cr);
		}
		char db[16];
		snprintf(db, sizeof(db), "%d", d);
		v2_draw_text(cr, db, cx, cy, "JetBrainsMono Nerd Font 11",
			is_today ? m->on_primary[0] : fg[0],
			is_today ? m->on_primary[1] : fg[1],
			is_today ? m->on_primary[2] : fg[2], 1.0, 1);
	}

	/* Center: Big HH:MM:SS ringed by 8 hourly weather nodes */
	double ccx = cal_w + ((double)w - cal_w - 200.0) * 0.5;
	double ccy = (double)h * 0.5;
	char hm[16], sec[8], date_s[48];
	strftime(hm, sizeof(hm), "%H:%M", &tm_n);
	strftime(sec, sizeof(sec), ":%S", &tm_n);
	strftime(date_s, sizeof(date_s), "%Y-%m-%d · %A", &tm_n);
	v2_draw_text(cr, hm, ccx - 22, ccy - 8, "JetBrainsMono Nerd Font Bold 38", fg[0], fg[1], fg[2], 1.0, 1);
	v2_draw_text(cr, sec, ccx + 54, ccy + 4, "JetBrainsMono Nerd Font Bold 14", mut[0], mut[1], mut[2], 0.9, 0);
	v2_draw_text(cr, date_s, ccx, ccy + 28, "Sans 11", mut[0], mut[1], mut[2], 0.9, 1);

	double orbit_off = app->clk_orbit.angle;
	for (int i = 0; i < 8; i++) {
		double ang = ((double)i / 8.0) * 2.0 * M_PI - M_PI * 0.5 + orbit_off;
		double nx = ccx + cos(ang) * 134.0;
		double ny = ccy + sin(ang) * 104.0;
		cairo_rounded_rect(cr, nx - 26, ny - 22, 52, 44, 12.0);
		cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.85);
		cairo_fill(cr);
		v2_draw_text(cr, app->weather_hourly_lbl[i][0] ? app->weather_hourly_lbl[i] : "--:00",
			nx, ny - 9, "JetBrainsMono Nerd Font 8.5", mut[0], mut[1], mut[2], 0.9, 1);
		char tb[16];
		snprintf(tb, sizeof(tb), "%d°", app->weather_loaded ? app->weather_hourly_t[i] : 22);
		v2_draw_text(cr, tb, nx, ny + 9, "JetBrainsMono Nerd Font Bold 11", fg[0], fg[1], fg[2], 1.0, 1);
	}

	/* Right: Big Temp + 4 circular rings */
	double rx = (double)w - 190.0;
	char big_t[24];
	if (app->weather_loaded) snprintf(big_t, sizeof(big_t), "%d°", app->weather_temp_c);
	else snprintf(big_t, sizeof(big_t), "--°");
	v2_draw_text(cr, big_t, rx + 95, 58, "JetBrainsMono Nerd Font Bold 44", pri[0], pri[1], pri[2], 1.0, 1);
	v2_draw_text(cr, app->weather_desc[0] ? app->weather_desc : "Clear", rx + 95, 102, "Sans 12", mut[0], mut[1], mut[2], 0.92, 1);
	const char *ml[4] = { "WIND", "HUM", "RAIN", "FEEL" };
	double mf[4] = { clamp_d(app->weather_wind_kmh/40.0, 0, 1), app->weather_humid/100.0, app->weather_rain_pct/100.0, 0.55 };
	for (int i = 0; i < 4; i++) {
		double cx = rx + 24 + i * 47;
		v2_draw_ring(cr, cx, 184, 18, 3.0, app->weather_loaded ? mf[i] : 0.25, pri, mut);
		v2_draw_text(cr, ml[i], cx, 214, "Sans 8", mut[0], mut[1], mut[2], 0.85, 1);
	}
}

static void on_usage_chart_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	const struct m3_palette *m = &app->m3;
	const double *bg = m->surface_container;
	const double *fg = m->on_surface;
	const double *mut = m->on_surface_variant;
	const double *pri = m->primary;

	cairo_rounded_rect(cr, 0, 0, (double)w, (double)h, 14.0);
	cairo_set_source_rgba(cr, bg[0], bg[1], bg[2], 0.92);
	cairo_fill(cr);

	time_t now = time(NULL);
	struct tm tm_n;
	localtime_r(&now, &tm_n);
	int today = (tm_n.tm_wday + 6) % 7;

	int mx = 60;
	for (int i = 0; i < 7; i++) if (app->usage_day_secs[i] > mx) mx = app->usage_day_secs[i];
	const char *dows[7] = {"Mon","Tue","Wed","Thu","Fri","Sat","Sun"};
	double bw = ((double)w - 40.0) / 7.0;
	for (int i = 0; i < 7; i++) {
		double frac = (double)app->usage_day_secs[i] / (double)mx;
		double bh = fmax(6.0, ((double)h - 46.0) * frac);
		double bx = 20.0 + i * bw + 6.0;
		double by = (double)h - 28.0 - bh;
		cairo_rounded_rect(cr, bx, by, bw - 12.0, bh, 6.0);
		if (i == today) cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.95);
		else cairo_set_source_rgba(cr, mut[0], mut[1], mut[2], 0.30);
		cairo_fill(cr);
		v2_draw_text(cr, dows[i], bx + (bw - 12.0) * 0.5, (double)h - 14.0,
			"Sans 9.5", mut[0], mut[1], mut[2], 0.9, 1);
	}
	(void)fg;
}

static void on_win_tab_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "win-tab"));
	if (app->win_hub_stack) {
		gtk_stack_set_visible_child_name(GTK_STACK(app->win_hub_stack), idx == 0 ? "usage" : "wins");
	}
	for (int i = 0; i < 2; i++) {
		if (!app->win_tab_btns[i]) continue;
		if (i == idx) gtk_widget_add_css_class(app->win_tab_btns[i], "di-chip-active");
		else gtk_widget_remove_css_class(app->win_tab_btns[i], "di-chip-active");
	}
}

static void rebuild_usage_list(struct bar_app *app) {
	if (!app || !app->usage_list_box) return;
	for (GtkWidget *c = gtk_widget_get_first_child(app->usage_list_box); c; ) {
		GtkWidget *next = gtk_widget_get_next_sibling(c);
		gtk_box_remove(GTK_BOX(app->usage_list_box), c);
		c = next;
	}
	time_t now = time(NULL);
	struct tm tm_n;
	localtime_r(&now, &tm_n);
	int today = (tm_n.tm_wday + 6) % 7;
	int total_s = app->usage_day_secs[today];
	int sum7 = 0, days7 = 0;
	for (int i = 0; i < 7; i++) if (app->usage_day_secs[i] > 0) { sum7 += app->usage_day_secs[i]; days7++; }
	int avg_s = (days7 > 0) ? (sum7 / days7) : total_s;
	char buf[64];
	if (app->usage_today_lbl) {
		snprintf(buf, sizeof(buf), "%dh %dm", total_s / 3600, (total_s % 3600) / 60);
		gtk_label_set_text(GTK_LABEL(app->usage_today_lbl), buf);
	}
	if (app->usage_avg_lbl) {
		snprintf(buf, sizeof(buf), "%dh %dm", avg_s / 3600, (avg_s % 3600) / 60);
		gtk_label_set_text(GTK_LABEL(app->usage_avg_lbl), buf);
	}
	if (app->usage_chart_area) gtk_widget_queue_draw(app->usage_chart_area);

	/* Sort top 8 copy */
	int n = app->num_usage_entries;
	if (n == 0) {
		GtkWidget *emp = gtk_label_new(TR("暂无使用记录，打开软件后自动统计", "No app usage recorded yet"));
		gtk_widget_add_css_class(emp, "di-subtitle");
		gtk_box_append(GTK_BOX(app->usage_list_box), emp);
		return;
	}
	struct usage_rec tmp[64];
	memcpy(tmp, app->usage_entries, sizeof(struct usage_rec) * (size_t)n);
	for (int i = 0; i < n; i++) {
		for (int j = i + 1; j < n; j++) {
			if (tmp[j].secs > tmp[i].secs) {
				struct usage_rec t = tmp[i]; tmp[i] = tmp[j]; tmp[j] = t;
			}
		}
	}
	int max_s = (tmp[0].secs > 0) ? tmp[0].secs : 1;
	int show = (n > 8) ? 8 : n;
	for (int i = 0; i < show; i++) {
		GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
		GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
		GtkWidget *nm = gtk_label_new(tmp[i].app_id);
		gtk_widget_set_hexpand(nm, TRUE);
		gtk_widget_set_halign(nm, GTK_ALIGN_START);
		gtk_widget_add_css_class(nm, "di-title");
		snprintf(buf, sizeof(buf), "%dh %dm %ds", tmp[i].secs / 3600, (tmp[i].secs % 3600) / 60, tmp[i].secs % 60);
		GtkWidget *dur = gtk_label_new(buf);
		gtk_widget_add_css_class(dur, "di-subtitle");
		gtk_box_append(GTK_BOX(top), nm);
		gtk_box_append(GTK_BOX(top), dur);
		GtkWidget *pb = gtk_progress_bar_new();
		gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pb), clamp_d((double)tmp[i].secs / (double)max_s, 0.03, 1.0));
		gtk_box_append(GTK_BOX(row), top);
		gtk_box_append(GTK_BOX(row), pb);
		gtk_box_append(GTK_BOX(app->usage_list_box), row);
	}
}

/* --- Visual Display Presets (EDID-safe!) --- */
static const struct { const char *tag; int w; int h; } DISP_PRESETS[8] = {
	{ "4K",   3840, 2160 },
	{ "QHD",  2560, 1440 },
	{ "FHD",  1920, 1080 },
	{ "HD+",  1600,  900 },
	{ "WXGA", 1366,  768 },
	{ "HD",   1280,  720 },
	{ "XGA",  1024,  768 },
	{ "SVGA",  800,  600 },
};

static bool __attribute__((unused)) disp_mode_is_supported(const struct bar_app *app, int w, int h) {
	if (!app || app->num_out_modes <= 0) return true;
	for (int i = 0; i < app->num_out_modes; i++) {
		if (app->out_modes[i].w == w && app->out_modes[i].h == h) return true;
	}
	return false;
}

static void on_disp_preview_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	const struct m3_palette *m = &app->m3;
	double mw = (double)w - 28.0, mh = (double)h - 46.0;
	double mx = 14.0, my = 12.0;
	cairo_rounded_rect(cr, mx, my, mw, mh, 12.0);
	cairo_set_source_rgba(cr, m->surface_container[0], m->surface_container[1], m->surface_container[2], 0.96);
	cairo_fill_preserve(cr);
	cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 0.72);
	cairo_set_line_width(cr, 2.5);
	cairo_stroke(cr);
	/* Monitor stand */
	cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.45);
	cairo_rectangle(cr, w * 0.5 - 12, my + mh + 2, 24, 16);
	cairo_fill(cr);
	cairo_rounded_rect(cr, w * 0.5 - 42, my + mh + 16, 84, 6, 3);
	cairo_fill(cr);
	v2_draw_text(cr, app->out_name[0] ? app->out_name : "Monitor", w * 0.5, my + mh * 0.42,
		"Sans Bold 13", m->on_surface[0], m->on_surface[1], m->on_surface[2], 1.0, 1);
	char buf[64];
	int dw = (app->disp_sel_w > 0) ? app->disp_sel_w : app->out_w;
	int dh = (app->disp_sel_h > 0) ? app->disp_sel_h : app->out_h;
	int hz = (app->disp_sel_hz > 0) ? app->disp_sel_hz : (app->out_mhz / 1000);
	snprintf(buf, sizeof(buf), "%d×%d @ %dHz", dw, dh, hz);
	v2_draw_text(cr, buf, w * 0.5, my + mh * 0.62,
		"JetBrainsMono Nerd Font 10.5", m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.95, 1);
}

static const char *disp_res_tag(int w, int h) {
	if (w == 3840 && h == 2160) return "4K";
	if (w == 3440 && h == 1440) return "UWQHD";
	if (w == 2560 && h == 1600) return "WQXGA";
	if (w == 2560 && h == 1440) return "QHD";
	if (w == 2560 && h == 1080) return "UWFHD";
	if (w == 1920 && h == 1200) return "WUXGA";
	if (w == 1920 && h == 1080) return "FHD";
	if (w == 1680 && h == 1050) return "WSXGA+";
	if (w == 1600 && h == 900)  return "HD+";
	if (w == 1440 && h == 900)  return "WXGA+";
	if (w == 1366 && h == 768)  return "WXGA";
	if (w == 1280 && h == 800)  return "WXGA";
	if (w == 1280 && h == 720)  return "HD";
	if (w == 1024 && h == 768)  return "XGA";
	if (w == 800  && h == 600)  return "SVGA";
	double ratio = (h > 0) ? ((double)w / (double)h) : 1.77;
	if (fabs(ratio - 1.6) < 0.05) return "16:10";
	if (fabs(ratio - 1.77) < 0.05) return "16:9";
	if (fabs(ratio - 1.33) < 0.05) return "4:3";
	if (ratio > 2.1) return "21:9";
	return "MODE";
}

static void disp_get_hz_bounds(const struct bar_app *app, int w, int h, int *min_hz, int *max_hz) {
	int lo = 999, hi = 0;
	if (app && app->num_out_modes > 0) {
		for (int i = 0; i < app->num_out_modes; i++) {
			if (app->out_modes[i].w == w && app->out_modes[i].h == h) {
				int hz = (int)lround((double)app->out_modes[i].mhz / 1000.0);
				if (hz > 0) {
					if (hz < lo) lo = hz;
					if (hz > hi) hi = hz;
				}
			}
		}
	}
	if (lo > hi) { lo = 60; hi = 240; }
	*min_hz = lo;
	*max_hz = hi;
}

static void disp_rebuild_preset_grid(struct bar_app *app) {
	if (!app || !app->disp_preset_grid) return;
	GtkWidget *c;
	while ((c = gtk_widget_get_first_child(app->disp_preset_grid)) != NULL) {
		gtk_grid_remove(GTK_GRID(app->disp_preset_grid), c);
	}
	for (int i = 0; i < 16; i++) app->disp_preset_btns[i] = NULL;
	app->disp_num_unique = 0;

	/* Collect deduplicated real EDID modes */
	if (app->num_out_modes > 0) {
		for (int i = 0; i < app->num_out_modes && app->disp_num_unique < 16; i++) {
			int w = app->out_modes[i].w, h = app->out_modes[i].h;
			if (w <= 0 || h <= 0) continue;
			bool dup = false;
			for (int k = 0; k < app->disp_num_unique; k++) {
				if (app->disp_mode_w[k] == w && app->disp_mode_h[k] == h) { dup = true; break; }
			}
			if (!dup) {
				app->disp_mode_w[app->disp_num_unique] = w;
				app->disp_mode_h[app->disp_num_unique] = h;
				app->disp_num_unique++;
			}
		}
	}
	/* Always ensure current active resolution is listed */
	if (app->out_w > 0 && app->out_h > 0) {
		bool found = false;
		for (int k = 0; k < app->disp_num_unique; k++) {
			if (app->disp_mode_w[k] == app->out_w && app->disp_mode_h[k] == app->out_h) {
				found = true; break;
			}
		}
		if (!found && app->disp_num_unique < 16) {
			app->disp_mode_w[app->disp_num_unique] = app->out_w;
			app->disp_mode_h[app->disp_num_unique] = app->out_h;
			app->disp_num_unique++;
		}
	}
	/* Fallback if IPC hasn't reported modes yet */
	if (app->disp_num_unique == 0) {
		for (int i = 0; i < 8; i++) {
			app->disp_mode_w[i] = DISP_PRESETS[i].w;
			app->disp_mode_h[i] = DISP_PRESETS[i].h;
		}
		app->disp_num_unique = 8;
	}
	/* Sort descending by pixel area */
	for (int i = 0; i < app->disp_num_unique; i++) {
		for (int j = i + 1; j < app->disp_num_unique; j++) {
			if ((long)app->disp_mode_w[j] * app->disp_mode_h[j] >
				(long)app->disp_mode_w[i] * app->disp_mode_h[i]) {
				int tw = app->disp_mode_w[i], th = app->disp_mode_h[i];
				app->disp_mode_w[i] = app->disp_mode_w[j];
				app->disp_mode_h[i] = app->disp_mode_h[j];
				app->disp_mode_w[j] = tw;
				app->disp_mode_h[j] = th;
			}
		}
	}
	for (int i = 0; i < app->disp_num_unique; i++) {
		int w = app->disp_mode_w[i], h = app->disp_mode_h[i];
		char dim_buf[32];
		snprintf(dim_buf, sizeof(dim_buf), "%d×%d", w, h);
		GtkWidget *pb = gtk_button_new();
		gtk_widget_add_css_class(pb, "disp-preset-btn");
		GtkWidget *pbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
		GtkWidget *tl = gtk_label_new(disp_res_tag(w, h));
		gtk_widget_add_css_class(tl, "disp-preset-name");
		gtk_widget_set_halign(tl, GTK_ALIGN_START);
		gtk_widget_set_hexpand(tl, TRUE);
		GtkWidget *dl = gtk_label_new(dim_buf);
		gtk_widget_add_css_class(dl, "disp-preset-dim");
		gtk_box_append(GTK_BOX(pbox), tl);
		gtk_box_append(GTK_BOX(pbox), dl);
		gtk_button_set_child(GTK_BUTTON(pb), pbox);
		g_object_set_data(G_OBJECT(pb), "disp-idx", GINT_TO_POINTER(i));
		g_signal_connect(pb, "clicked", G_CALLBACK(on_disp_preset_clicked), app);
		app->disp_preset_btns[i] = pb;
		gtk_grid_attach(GTK_GRID(app->disp_preset_grid), pb, i % 2, i / 2, 1, 1);
	}
	app->disp_built_src_count = app->num_out_modes;
}

static void sync_disp_preset_ui(struct bar_app *app) {
	if (!app) return;
	if (app->disp_sel_w <= 0) app->disp_sel_w = (app->out_w > 0) ? app->out_w : 1920;
	if (app->disp_sel_h <= 0) app->disp_sel_h = (app->out_h > 0) ? app->out_h : 1080;
	if (app->disp_sel_hz <= 0) app->disp_sel_hz = (app->out_mhz > 0) ? (app->out_mhz / 1000) : 60;
	if (app->disp_built_src_count != app->num_out_modes) {
		disp_rebuild_preset_grid(app);
	}
	for (int i = 0; i < app->disp_num_unique; i++) {
		GtkWidget *b = app->disp_preset_btns[i];
		if (!b) continue;
		if (app->disp_sel_w == app->disp_mode_w[i] && app->disp_sel_h == app->disp_mode_h[i])
			gtk_widget_add_css_class(b, "disp-preset-active");
		else
			gtk_widget_remove_css_class(b, "disp-preset-active");
	}
	if (app->disp_hz_scale) {
		int lo = 60, hi = 240;
		disp_get_hz_bounds(app, app->disp_sel_w, app->disp_sel_h, &lo, &hi);
		if (hi <= lo) hi = lo + 1;
		gtk_range_set_range(GTK_RANGE(app->disp_hz_scale), (double)lo, (double)hi);
		gtk_widget_set_sensitive(app->disp_hz_scale, hi > lo + 1);
		if (app->disp_sel_hz < lo) app->disp_sel_hz = lo;
		if (app->disp_sel_hz > hi) app->disp_sel_hz = hi;
	}
	if (app->disp_hz_lbl) {
		char hb[16];
		snprintf(hb, sizeof(hb), "%d Hz", app->disp_sel_hz);
		gtk_label_set_text(GTK_LABEL(app->disp_hz_lbl), hb);
	}
	if (app->disp_preview_area) gtk_widget_queue_draw(app->disp_preview_area);
}

static void on_disp_preset_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "disp-idx"));
	if (i < 0 || i >= app->disp_num_unique) return;
	app->disp_sel_w = app->disp_mode_w[i];
	app->disp_sel_h = app->disp_mode_h[i];
	if (app->menu_w_spin) gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_w_spin), app->disp_sel_w);
	if (app->menu_h_spin) gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_h_spin), app->disp_sel_h);
	sync_disp_preset_ui(app);
}

static void on_disp_hz_scale_changed(GtkRange *range, gpointer data) {
	struct bar_app *app = data;
	app->disp_sel_hz = (int)lround(gtk_range_get_value(range));
	if (app->menu_hz_spin) gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_hz_spin), app->disp_sel_hz);
	sync_disp_preset_ui(app);
}

/* --- Feature 5: Desktop Widgets & Grid Editor --- */
static void save_widgets(const struct bar_app *app) {
	if (!app || !app->widgets) return;
	const char *cfg = g_get_user_config_dir();
	if (!cfg) return;
	char dir[512];
	snprintf(dir, sizeof(dir), "%s/kasumi", cfg);
	g_mkdir_with_parents(dir, 0755);
	char path[560];
	snprintf(path, sizeof(path), "%s/widgets.conf", dir);
	FILE *fp = fopen(path, "w");
	if (!fp) return;
	for (guint i = 0; i < app->widgets->len; i++) {
		struct desk_widget *dw = g_ptr_array_index(app->widgets, i);
		char clean[512];
		g_strlcpy(clean, dw->note, sizeof(clean));
		for (char *p = clean; *p; p++) if (*p == '\n') *p = '\\';
		fprintf(fp, "W %d %d %d %d %d %s\n", dw->type, dw->x, dw->y, dw->w, dw->h, clean);
	}
	fclose(fp);
}

static void on_desk_widget_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	struct desk_widget *dw = data;
	struct bar_app *app = g_object_get_data(G_OBJECT(area), "bar-app");
	if (!app || !dw) return;
	const struct m3_palette *m = &app->m3;
	const double *fg = m->on_surface;
	const double *mut = m->on_surface_variant;
	const double *pri = m->primary;

	if (dw->type == 0) {
		/* Clock widget */
		time_t now = time(NULL);
		struct tm tm_n;
		localtime_r(&now, &tm_n);
		char hm[16], dt[48];
		strftime(hm, sizeof(hm), "%H:%M", &tm_n);
		strftime(dt, sizeof(dt), "%m月%d日 · %A", &tm_n);
		v2_draw_text(cr, hm, w * 0.5, h * 0.38, "JetBrainsMono Nerd Font Bold 34", fg[0], fg[1], fg[2], 1.0, 1);
		v2_draw_text(cr, dt, w * 0.5, h * 0.74, "Sans 12", mut[0], mut[1], mut[2], 0.92, 1);
	} else if (dw->type == 1) {
		/* Media widget */
		v2_draw_cover_circle(cr, app, 40, h * 0.5, 30);
		v2_draw_text(cr, app->media_track_str[0] ? app->media_track_str : TR("暂无播放", "Nothing Playing"),
			82, h * 0.36, "Sans Bold 13", fg[0], fg[1], fg[2], 1.0, 0);
		v2_draw_text(cr, app->media_artist_str[0] ? app->media_artist_str : "MPRIS",
			82, h * 0.66, "Sans 11", mut[0], mut[1], mut[2], 0.9, 0);
	} else if (dw->type == 2) {
		/* Sysmon widget */
		v2_draw_ring(cr, 48, h * 0.5, 28, 5.0, app->cpu_pct / 100.0, pri, mut);
		char b[32];
		snprintf(b, sizeof(b), "%.0f%%", app->cpu_pct);
		v2_draw_text(cr, b, 48, h * 0.45, "JetBrainsMono Nerd Font Bold 12", fg[0], fg[1], fg[2], 1.0, 1);
		v2_draw_text(cr, "CPU", 48, h * 0.64, "Sans 9", mut[0], mut[1], mut[2], 0.9, 1);
		v2_draw_ring(cr, w - 48, h * 0.5, 28, 5.0, app->ram_pct / 100.0, pri, mut);
		snprintf(b, sizeof(b), "%.0f%%", app->ram_pct);
		v2_draw_text(cr, b, w - 48, h * 0.45, "JetBrainsMono Nerd Font Bold 12", fg[0], fg[1], fg[2], 1.0, 1);
		v2_draw_text(cr, "RAM", w - 48, h * 0.64, "Sans 9", mut[0], mut[1], mut[2], 0.9, 1);
	} else if (dw->type == 3) {
		/* Weather widget */
		char tb[24];
		if (app->weather_loaded) snprintf(tb, sizeof(tb), "%d°C", app->weather_temp_c);
		else snprintf(tb, sizeof(tb), "--°C");
		v2_draw_text(cr, "☀", 38, h * 0.5, "Sans 28", pri[0], pri[1], pri[2], 0.95, 1);
		v2_draw_text(cr, tb, 76, h * 0.38, "JetBrainsMono Nerd Font Bold 24", fg[0], fg[1], fg[2], 1.0, 0);
		v2_draw_text(cr, app->weather_desc[0] ? app->weather_desc : TR("天气", "Weather"),
			76, h * 0.70, "Sans 11.5", mut[0], mut[1], mut[2], 0.9, 0);
	} else if (dw->type == 5) {
		/* Live Cava Spectrum widget */
		int nb = 18;
		double bw = (double)w / (double)nb;
		for (int i = 0; i < nb; i++) {
			int bi = (i * EQ_BARS) / nb;
			double amp = app->media_playing ? clamp_d(app->eq_bars[bi], 0.08, 1.0) : (0.12 + 0.08 * sin(app->hub_wave_phase + i * 0.5));
			double bh = amp * ((double)h - 14.0);
			cairo_rounded_rect(cr, i * bw + 2, h - 6 - bh, bw - 4, bh, 3.0);
			cairo_set_source_rgba(cr, pri[0], pri[1], pri[2], 0.55 + amp * 0.45);
			cairo_fill(cr);
		}
	}
}

static void widget_update_input_region(struct bar_app *app) {
	if (!app || !app->widget_win) return;
	GdkSurface *surf = gtk_native_get_surface(GTK_NATIVE(app->widget_win));
	if (!surf) return;
	if (app->widgets_edit_mode) {
		int ow = (app->out_w > 0) ? app->out_w : 1280;
		int oh = (app->out_h > 0) ? app->out_h : 720;
		cairo_rectangle_int_t rc = { 0, 0, ow, oh };
		cairo_region_t *reg = cairo_region_create_rectangle(&rc);
		gdk_surface_set_input_region(surf, reg);
		cairo_region_destroy(reg);
	} else {
		cairo_region_t *reg = cairo_region_create();
		if (app->widgets) {
			for (guint i = 0; i < app->widgets->len; i++) {
				struct desk_widget *dw = g_ptr_array_index(app->widgets, i);
				cairo_rectangle_int_t rc = { dw->x, dw->y, dw->w, dw->h };
				cairo_region_union_rectangle(reg, &rc);
			}
		}
		gdk_surface_set_input_region(surf, reg);
		cairo_region_destroy(reg);
	}
}

static void sync_widget_selection_css(struct bar_app *app) {
	if (!app || !app->widgets) return;
	for (guint i = 0; i < app->widgets->len; i++) {
		struct desk_widget *dw = g_ptr_array_index(app->widgets, i);
		if (!dw->card) continue;
		if (app->widgets_edit_mode && (int)i == app->widget_sel_idx)
			gtk_widget_add_css_class(dw->card, "desk-widget-sel");
		else
			gtk_widget_remove_css_class(dw->card, "desk-widget-sel");
	}
}

static void on_widget_drag_begin(GtkGestureDrag *g, double sx, double sy, gpointer data) {
	struct desk_widget *dw = data;
	struct bar_app *app = g_object_get_data(G_OBJECT(g), "bar-app");
	if (!app || !app->widgets_edit_mode) return;
	for (guint i = 0; i < app->widgets->len; i++) {
		if (g_ptr_array_index(app->widgets, i) == dw) {
			app->widget_sel_idx = (int)i;
			app->widget_drag_idx = (int)i;
			app->widget_dragging = true;
			app->widget_drag_sx = dw->x;
			app->widget_drag_sy = dw->y;
			app->widget_drag_ox = sx;
			app->widget_drag_oy = sy;
			break;
		}
	}
	sync_widget_selection_css(app);
}

static void on_widget_drag_update(GtkGestureDrag *g, double dx, double dy, gpointer data) {
	struct desk_widget *dw = data;
	struct bar_app *app = g_object_get_data(G_OBJECT(g), "bar-app");
	if (!app || !app->widgets_edit_mode || !app->widget_dragging) return;
	int nx = (int)lround(app->widget_drag_sx + dx);
	int ny = (int)lround(app->widget_drag_sy + dy);
	if (app->widgets_snap && app->widgets_grid > 1) {
		int gs = app->widgets_grid;
		nx = ((nx + gs / 2) / gs) * gs;
		ny = ((ny + gs / 2) / gs) * gs;
	}
	if (nx < 0) nx = 0;
	if (ny < 0) ny = 0;
	dw->x = nx;
	dw->y = ny;
	gtk_fixed_move(GTK_FIXED(app->widget_fixed), dw->card, nx, ny);
}

static void on_widget_drag_end(GtkGestureDrag *g, double dx, double dy, gpointer data) {
	(void)dx; (void)dy; (void)data;
	struct bar_app *app = g_object_get_data(G_OBJECT(g), "bar-app");
	if (!app) return;
	app->widget_dragging = false;
	save_widgets(app);
}

static void on_widget_note_changed(GtkTextBuffer *buf, gpointer data) {
	struct desk_widget *dw = data;
	GtkTextIter s, e;
	gtk_text_buffer_get_bounds(buf, &s, &e);
	char *txt = gtk_text_buffer_get_text(buf, &s, &e, FALSE);
	if (txt) {
		g_strlcpy(dw->note, txt, sizeof(dw->note));
		g_free(txt);
	}
}

static void widget_spawn_card(struct bar_app *app, struct desk_widget *dw) {
	if (!app || !app->widget_fixed || !dw) return;
	GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	gtk_widget_add_css_class(card, "desk-widget-card");
	gtk_widget_set_size_request(card, dw->w, dw->h);

	if (dw->type == 4) {
		GtkWidget *tv = gtk_text_view_new();
		gtk_widget_add_css_class(tv, "widget-note-tv");
		gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
		gtk_widget_set_hexpand(tv, TRUE);
		gtk_widget_set_vexpand(tv, TRUE);
		GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
		gtk_text_buffer_set_text(buf, dw->note[0] ? dw->note : TR("点击输入便签…", "Type a note…"), -1);
		g_signal_connect(buf, "changed", G_CALLBACK(on_widget_note_changed), dw);
		dw->tv = tv;
		gtk_box_append(GTK_BOX(card), tv);
	} else {
		GtkWidget *da = gtk_drawing_area_new();
		gtk_widget_set_hexpand(da, TRUE);
		gtk_widget_set_vexpand(da, TRUE);
		g_object_set_data(G_OBJECT(da), "bar-app", app);
		gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da), on_desk_widget_draw, dw, NULL);
		dw->draw = da;
		gtk_box_append(GTK_BOX(card), da);
	}

	GtkGesture *drag = gtk_gesture_drag_new();
	g_object_set_data(G_OBJECT(drag), "bar-app", app);
	g_signal_connect(drag, "drag-begin", G_CALLBACK(on_widget_drag_begin), dw);
	g_signal_connect(drag, "drag-update", G_CALLBACK(on_widget_drag_update), dw);
	g_signal_connect(drag, "drag-end", G_CALLBACK(on_widget_drag_end), dw);
	gtk_widget_add_controller(card, GTK_EVENT_CONTROLLER(drag));

	dw->card = card;
	gtk_fixed_put(GTK_FIXED(app->widget_fixed), card, dw->x, dw->y);
}

static void on_widget_grid_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app || !app->widgets_edit_mode) return;
	cairo_set_source_rgba(cr, 0.04, 0.06, 0.10, 0.28);
	cairo_paint(cr);
	int gs = (app->widgets_grid >= 8) ? app->widgets_grid : 16;
	cairo_set_source_rgba(cr, 0.45, 0.85, 1.0, 0.12);
	cairo_set_line_width(cr, 1.0);
	for (int x = 0; x < w; x += gs) {
		cairo_move_to(cr, x + 0.5, 0);
		cairo_line_to(cr, x + 0.5, h);
	}
	for (int y = 0; y < h; y += gs) {
		cairo_move_to(cr, 0, y + 0.5);
		cairo_line_to(cr, w, y + 0.5);
	}
	cairo_stroke(cr);
	/* Center crosshair axes (Noctalia style) */
	cairo_set_source_rgba(cr, 0.45, 0.90, 1.0, 0.48);
	cairo_set_line_width(cr, 1.4);
	cairo_move_to(cr, w * 0.5, 0); cairo_line_to(cr, w * 0.5, h);
	cairo_move_to(cr, 0, h * 0.5); cairo_line_to(cr, w, h * 0.5);
	cairo_stroke(cr);
}

static void set_widget_edit_mode(struct bar_app *app, bool edit) {
	if (!app || !app->widget_win) return;
	app->widgets_edit_mode = edit;
	if (app->widget_toolbar) gtk_widget_set_visible(app->widget_toolbar, edit);
	if (app->widget_grid_area) gtk_widget_queue_draw(app->widget_grid_area);
	sync_widget_selection_css(app);
	widget_update_input_region(app);
	ipc_send(app, edit ? "WIDGET_EDIT 1\n" : "WIDGET_EDIT 0\n");
	if (!edit) save_widgets(app);
}

static void on_widget_add_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	int type = app->widget_type_dd ? (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(app->widget_type_dd)) : 0;
	static const int def_w[6] = { 210, 260, 220, 196, 220, 240 };
	static const int def_h[6] = { 104,  88, 108,  96, 130,  76 };
	if (type < 0 || type > 5) type = 0;
	struct desk_widget *dw = g_new0(struct desk_widget, 1);
	dw->type = type;
	dw->w = def_w[type];
	dw->h = def_h[type];
	dw->x = 48 + (int)(app->widgets->len * 24) % 240;
	dw->y = 64 + (int)(app->widgets->len * 24) % 160;
	g_ptr_array_add(app->widgets, dw);
	app->widget_sel_idx = (int)app->widgets->len - 1;
	widget_spawn_card(app, dw);
	sync_widget_selection_css(app);
	save_widgets(app);
}

static void on_widget_del_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (!app->widgets || app->widget_sel_idx < 0 || app->widget_sel_idx >= (int)app->widgets->len) return;
	struct desk_widget *dw = g_ptr_array_index(app->widgets, app->widget_sel_idx);
	if (dw->card && app->widget_fixed) gtk_fixed_remove(GTK_FIXED(app->widget_fixed), dw->card);
	g_ptr_array_remove_index(app->widgets, (guint)app->widget_sel_idx);
	g_free(dw);
	app->widget_sel_idx = (app->widgets->len > 0) ? (int)app->widgets->len - 1 : -1;
	sync_widget_selection_css(app);
	save_widgets(app);
}

static void on_widget_snap_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	app->widgets_snap = !app->widgets_snap;
	if (app->widget_snap_btn) {
		gtk_button_set_label(GTK_BUTTON(app->widget_snap_btn),
			app->widgets_snap ? TR("网格: 开", "Grid: On") : TR("网格: 关", "Grid: Off"));
	}
	save_bar_settings(app);
}

static void on_widget_grid_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
	(void)pspec;
	struct bar_app *app = data;
	guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
	static const int vals[4] = { 8, 16, 24, 32 };
	if (sel < 4) app->widgets_grid = vals[sel];
	if (app->widget_grid_area) gtk_widget_queue_draw(app->widget_grid_area);
	save_bar_settings(app);
}

static void on_widget_done_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	set_widget_edit_mode(data, false);
}

static void on_open_widget_editor_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	hide_island(app);
	set_widget_edit_mode(app, !app->widgets_edit_mode);
}

static void load_widgets(struct bar_app *app) {
	if (!app || !app->widgets) return;
	const char *cfg = g_get_user_config_dir();
	if (!cfg) return;
	char path[560];
	snprintf(path, sizeof(path), "%s/kasumi/widgets.conf", cfg);
	FILE *fp = fopen(path, "r");
	if (!fp) return;
	char line[600];
	while (fgets(line, sizeof(line), fp)) {
		int t = 0, x = 0, y = 0, w = 200, h = 100;
		char note[512] = {0};
		if (sscanf(line, "W %d %d %d %d %d %511[^\n]", &t, &x, &y, &w, &h, note) >= 5) {
			if (t < 0 || t > 5) continue;
			struct desk_widget *dw = g_new0(struct desk_widget, 1);
			dw->type = t; dw->x = x; dw->y = y; dw->w = w; dw->h = h;
			for (char *p = note; *p; p++) if (*p == '\\') *p = '\n';
			g_strlcpy(dw->note, note, sizeof(dw->note));
			g_ptr_array_add(app->widgets, dw);
			widget_spawn_card(app, dw);
		}
	}
	fclose(fp);
}

static void build_widget_window(struct bar_app *app, GtkApplication *gtk_app) {
	if (!app->widgets) app->widgets = g_ptr_array_new();
	app->widget_sel_idx = -1;
	if (app->widgets_grid < 8) app->widgets_grid = 16;

	app->widget_win = gtk_application_window_new(gtk_app);
	gtk_window_set_decorated(GTK_WINDOW(app->widget_win), FALSE);
	gtk_window_set_hide_on_close(GTK_WINDOW(app->widget_win), TRUE);
	gtk_window_set_title(GTK_WINDOW(app->widget_win), "__tiny_niri_widgets__");
	int ow = (app->out_w > 0) ? app->out_w : 1280;
	int oh = (app->out_h > 0) ? app->out_h : 720;
	gtk_window_set_default_size(GTK_WINDOW(app->widget_win), ow, oh - 42);
	gtk_widget_add_css_class(app->widget_win, "di-overlay-win");

	GtkWidget *ov = gtk_overlay_new();
	app->widget_grid_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->widget_grid_area, TRUE);
	gtk_widget_set_vexpand(app->widget_grid_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->widget_grid_area), on_widget_grid_draw, app, NULL);
	gtk_overlay_set_child(GTK_OVERLAY(ov), app->widget_grid_area);

	app->widget_fixed = gtk_fixed_new();
	gtk_overlay_add_overlay(GTK_OVERLAY(ov), app->widget_fixed);

	/* Floating Noctalia-style editor toolbar pill */
	app->widget_toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_add_css_class(app->widget_toolbar, "widget-toolbar-pill");
	gtk_widget_set_halign(app->widget_toolbar, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(app->widget_toolbar, GTK_ALIGN_START);
	gtk_widget_set_margin_top(app->widget_toolbar, 18);
	gtk_widget_set_visible(app->widget_toolbar, FALSE);

	GtkWidget *badge = gtk_label_new(TR("桌面小组件", "Widgets"));
	gtk_widget_add_css_class(badge, "widget-badge");
	static const char *const wtypes[] = { "时钟", "音乐", "系统监控", "天气", "便签", "频谱", NULL };
	app->widget_type_dd = gtk_drop_down_new_from_strings(wtypes);
	GtkWidget *add_b = gtk_button_new_with_label("+");
	gtk_widget_add_css_class(add_b, "widget-tool-btn");
	g_signal_connect(add_b, "clicked", G_CALLBACK(on_widget_add_clicked), app);
	GtkWidget *del_b = gtk_button_new_with_label("🗑");
	gtk_widget_add_css_class(del_b, "widget-del-btn");
	g_signal_connect(del_b, "clicked", G_CALLBACK(on_widget_del_clicked), app);
	app->widget_snap_btn = gtk_button_new_with_label(app->widgets_snap ? TR("网格: 开", "Grid: On") : TR("网格: 关", "Grid: Off"));
	gtk_widget_add_css_class(app->widget_snap_btn, "widget-tool-btn");
	g_signal_connect(app->widget_snap_btn, "clicked", G_CALLBACK(on_widget_snap_clicked), app);
	static const char *const gsizes[] = { "8", "16", "24", "32", NULL };
	app->widget_grid_dd = gtk_drop_down_new_from_strings(gsizes);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(app->widget_grid_dd), 1);
	g_signal_connect(app->widget_grid_dd, "notify::selected", G_CALLBACK(on_widget_grid_changed), app);
	GtkWidget *done_b = gtk_button_new_with_label(TR("完成", "Done"));
	gtk_widget_add_css_class(done_b, "widget-done-btn");
	g_signal_connect(done_b, "clicked", G_CALLBACK(on_widget_done_clicked), app);

	gtk_box_append(GTK_BOX(app->widget_toolbar), badge);
	gtk_box_append(GTK_BOX(app->widget_toolbar), app->widget_type_dd);
	gtk_box_append(GTK_BOX(app->widget_toolbar), add_b);
	gtk_box_append(GTK_BOX(app->widget_toolbar), del_b);
	gtk_box_append(GTK_BOX(app->widget_toolbar), app->widget_snap_btn);
	gtk_box_append(GTK_BOX(app->widget_toolbar), app->widget_grid_dd);
	gtk_box_append(GTK_BOX(app->widget_toolbar), done_b);
	gtk_overlay_add_overlay(GTK_OVERLAY(ov), app->widget_toolbar);

	gtk_window_set_child(GTK_WINDOW(app->widget_win), ov);
	load_widgets(app);
	gtk_window_present(GTK_WINDOW(app->widget_win));
	widget_update_input_region(app);
}


static void on_s2_win_clicked(GtkButton *btn, gpointer data) {
	toggle_island(data, ISLAND_WINDOWS, GTK_WIDGET(btn));
}

static void on_activate(GtkApplication *gtk_app, gpointer user_data) {
	struct bar_app *app = user_data;
	app->gtk_app = gtk_app;

	GtkSettings *settings = gtk_settings_get_default();
	if (settings) {
		g_object_set(settings, "gtk-interface-color-scheme",
			GTK_INTERFACE_COLOR_SCHEME_DARK, NULL);
	}

	app->seed_r = 0.816;
	app->seed_g = 0.737;
	app->seed_b = 1.000;
	app->is_light_theme = false;
	load_bar_settings(app);
	compute_m3_palette(&app->m3, app->seed_r, app->seed_g, app->seed_b, app->is_light_theme);
	app->m3_to = app->m3;
	app->css_provider = gtk_css_provider_new();
	apply_m3_theme_css_pal(app, &app->m3);
	gtk_style_context_add_provider_for_display(
		gdk_display_get_default(),
		GTK_STYLE_PROVIDER(app->css_provider),
		GTK_STYLE_PROVIDER_PRIORITY_USER);

	/* Preload RsvgHandles cleanly (zero runtime texture-atlas churn) */
	app->h_arch = load_svg_file_handle(app, detect_distro_logo_filename());
	if (!app->h_arch) app->h_arch = load_svg_file_handle(app, "linux_icon.svg");
	app->h_bt = load_svg_file_handle(app, "bluetooth.svg");
	app->h_wifi = load_svg_file_handle(app, "wifi_logo.svg");
	app->h_bat = load_svg_file_handle(app, "battery_charge.svg");
	app->h_search = load_svg_file_handle(app, "searchmag.svg");
	app->h_hp = load_svg_mem_handle(SVG_HEADPHONES);
	app->h_power = load_svg_mem_handle(SVG_POWER);
	app->h_play = load_svg_mem_handle(SVG_PLAY);
	app->h_pause = load_svg_mem_handle(SVG_PAUSE);
	app->h_vol = load_svg_mem_handle(SVG_VOL);
	app->h_mute = load_svg_mem_handle(SVG_MUTE);
	app->h_moon = load_svg_mem_handle(SVG_MOON);
	app->h_sun = load_svg_mem_handle(SVG_SUN);

	rebuild_ws_surfaces(app);
	init_ws_layout_state(app);

	/* 1. Top borderless Material You capsule bar */
	app->bar_win = gtk_application_window_new(gtk_app);
	gtk_window_set_decorated(GTK_WINDOW(app->bar_win), FALSE);
	gtk_window_set_title(GTK_WINDOW(app->bar_win), "__tiny_niri_bar__");
	gtk_window_set_default_size(GTK_WINDOW(app->bar_win), 1260, 42);
	gtk_widget_add_css_class(app->bar_win, "sb-window");

	app->bar_root = gtk_center_box_new();
	gtk_widget_add_css_class(app->bar_root, "sb-root");
	gtk_widget_set_valign(app->bar_root, GTK_ALIGN_FILL);

	GtkWidget *left_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_valign(left_box, GTK_ALIGN_CENTER);

	app->arch_btn = make_pill_button();
	gtk_widget_add_css_class(app->arch_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->arch_btn, PILL_H, PILL_H);
	app->arch_img = make_vector_icon(app, NULL, NULL, 22, ICON_ARCH);
	gtk_button_set_child(GTK_BUTTON(app->arch_btn), app->arch_img);
	g_signal_connect(app->arch_btn, "clicked", G_CALLBACK(on_arch_clicked), app);
	GtkEventController *hover = gtk_event_controller_motion_new();
	g_signal_connect(hover, "enter", G_CALLBACK(on_arch_hover_enter), app);
	g_signal_connect(hover, "leave", G_CALLBACK(on_arch_hover_leave), app);
	gtk_widget_add_controller(app->arch_btn, hover);

	app->bt_btn = make_pill_button();
	gtk_widget_add_css_class(app->bt_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->bt_btn, PILL_H, PILL_H);
	app->bt_img = make_vector_icon(app, NULL, SVG_BT_BOLD, 19, ICON_BAR_FG);
	gtk_button_set_child(GTK_BUTTON(app->bt_btn), app->bt_img);
	g_signal_connect(app->bt_btn, "clicked", G_CALLBACK(on_bt_clicked), app);

	app->media_btn = make_pill_button();
	GtkWidget *media_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_valign(media_box, GTK_ALIGN_CENTER);
	app->media_cover_bar = gtk_image_new();
	gtk_image_set_pixel_size(GTK_IMAGE(app->media_cover_bar), 22);
	gtk_widget_set_size_request(app->media_cover_bar, 22, 22);
	gtk_widget_set_halign(app->media_cover_bar, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(app->media_cover_bar, GTK_ALIGN_CENTER);
	gtk_widget_set_hexpand(app->media_cover_bar, FALSE);
	gtk_widget_set_vexpand(app->media_cover_bar, FALSE);
	gtk_widget_set_overflow(app->media_cover_bar, GTK_OVERFLOW_HIDDEN);
	gtk_widget_add_css_class(app->media_cover_bar, "media-cover-bar");
	gtk_widget_set_visible(app->media_cover_bar, FALSE);
	app->media_img = make_vector_icon(app, NULL, NULL, 18, ICON_MEDIA_BAR);
	app->media_eq_bar = gtk_drawing_area_new();
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->media_eq_bar), 56);
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->media_eq_bar), 16);
	gtk_widget_set_valign(app->media_eq_bar, GTK_ALIGN_CENTER);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->media_eq_bar),
		on_media_bar_eq_draw, app, NULL);
	app->media_bar_eq_tick = gtk_widget_add_tick_callback(
		app->media_eq_bar, on_media_bar_eq_tick, app, NULL);
	app->media_lbl = gtk_label_new("--");
	gtk_label_set_ellipsize(GTK_LABEL(app->media_lbl), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars(GTK_LABEL(app->media_lbl), 18);
	gtk_widget_add_css_class(app->media_lbl, "sb-lbl-muted");
	gtk_widget_set_visible(app->media_lbl, FALSE);
	gtk_box_append(GTK_BOX(media_box), app->media_cover_bar);
	gtk_box_append(GTK_BOX(media_box), app->media_img);
	gtk_box_append(GTK_BOX(media_box), app->media_eq_bar);
	gtk_box_append(GTK_BOX(media_box), app->media_lbl);
	gtk_button_set_child(GTK_BUTTON(app->media_btn), media_box);
	g_signal_connect(app->media_btn, "clicked", G_CALLBACK(on_media_clicked), app);

	app->ws_area = gtk_drawing_area_new();
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->ws_area),
		ws_area_w(app->num_workspaces));
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->ws_area), WS_AREA_H);
	gtk_widget_set_valign(app->ws_area, GTK_ALIGN_CENTER);
	gtk_widget_set_cursor_from_name(app->ws_area, "pointer");
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->ws_area), on_ws_draw, app, NULL);

	GtkGesture *ws_click = gtk_gesture_click_new();
	g_signal_connect(ws_click, "pressed", G_CALLBACK(on_ws_pressed), app);
	gtk_widget_add_controller(app->ws_area, GTK_EVENT_CONTROLLER(ws_click));

	GtkEventController *ws_motion = gtk_event_controller_motion_new();
	g_signal_connect(ws_motion, "motion", G_CALLBACK(on_ws_motion), app);
	g_signal_connect(ws_motion, "leave", G_CALLBACK(on_ws_leave), app);
	gtk_widget_add_controller(app->ws_area, ws_motion);

	app->wp_btn = make_pill_button();
	gtk_widget_add_css_class(app->wp_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->wp_btn, PILL_H, PILL_H);
	app->wp_img = make_vector_icon(app, NULL, SVG_WP_BOLD, 19, ICON_BAR_FG);
	gtk_button_set_child(GTK_BUTTON(app->wp_btn), app->wp_img);
	g_signal_connect(app->wp_btn, "clicked", G_CALLBACK(on_wp_top_clicked), app);

	app->s2_left_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_widget_set_valign(app->s2_left_group, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(app->s2_left_group), app->arch_btn);
	gtk_box_append(GTK_BOX(app->s2_left_group), app->wp_btn);

	gtk_box_append(GTK_BOX(left_box), app->s2_left_group);
	gtk_box_append(GTK_BOX(left_box), app->ws_area);
	gtk_box_append(GTK_BOX(left_box), app->media_btn);

	/* Center group (clock centered) */
	GtkWidget *center_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
	gtk_widget_set_valign(center_box, GTK_ALIGN_CENTER);

	app->clock_btn = make_pill_button();
	gtk_widget_add_css_class(app->clock_btn, "sb-clock");
	gtk_button_set_label(GTK_BUTTON(app->clock_btn), "-- : --");
	g_signal_connect(app->clock_btn, "clicked", G_CALLBACK(on_clock_clicked), app);

	gtk_box_append(GTK_BOX(center_box), app->clock_btn);

	/* Right group */
	GtkWidget *right_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_valign(right_box, GTK_ALIGN_CENTER);

	app->wifi_btn = make_pill_button();
	gtk_widget_add_css_class(app->wifi_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->wifi_btn, PILL_H, PILL_H);
	GtkWidget *wifi_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_set_halign(wifi_box, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(wifi_box, GTK_ALIGN_CENTER);
	app->wifi_img = make_vector_icon(app, NULL, SVG_WIFI_BOLD, 20, ICON_BAR_FG);
	app->wifi_lbl = gtk_label_new("--");
	gtk_label_set_ellipsize(GTK_LABEL(app->wifi_lbl), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars(GTK_LABEL(app->wifi_lbl), 14);
	gtk_widget_add_css_class(app->wifi_lbl, "sb-lbl");
	gtk_widget_set_visible(app->wifi_lbl, FALSE);
	gtk_box_append(GTK_BOX(wifi_box), app->wifi_img);
	gtk_box_append(GTK_BOX(wifi_box), app->wifi_lbl);
	gtk_button_set_child(GTK_BUTTON(app->wifi_btn), wifi_box);
	g_signal_connect(app->wifi_btn, "clicked", G_CALLBACK(on_wifi_clicked), app);

	app->vol_btn = make_pill_button();
	GtkWidget *vol_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign(vol_box, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(vol_box, GTK_ALIGN_CENTER);
	app->vol_lbl = gtk_label_new("--%");
	gtk_widget_add_css_class(app->vol_lbl, "sb-num");
	gtk_widget_set_visible(app->vol_lbl, TRUE);
	app->vol_img = make_vector_icon(app, NULL, SVG_HP_BOLD, 20, ICON_BAR_FG);
	gtk_box_append(GTK_BOX(vol_box), app->vol_img);
	gtk_box_append(GTK_BOX(vol_box), app->vol_lbl);
	gtk_button_set_child(GTK_BUTTON(app->vol_btn), vol_box);
	g_signal_connect(app->vol_btn, "clicked", G_CALLBACK(on_vol_clicked), app);
	GtkEventController *scroll = gtk_event_controller_scroll_new(
		GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
	g_signal_connect(scroll, "scroll", G_CALLBACK(on_vol_scroll), app);
	gtk_widget_add_controller(app->vol_btn, scroll);

	app->bat_btn = make_pill_button();
	GtkWidget *bat_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_valign(bat_box, GTK_ALIGN_CENTER);
	app->bat_img = make_vector_icon(app, app->h_bat, NULL, 20, ICON_BAR_FG);
	app->bat_lbl = gtk_label_new("100%");
	gtk_widget_add_css_class(app->bat_lbl, "sb-num");
	gtk_box_append(GTK_BOX(bat_box), app->bat_img);
	gtk_box_append(GTK_BOX(bat_box), app->bat_lbl);
	gtk_button_set_child(GTK_BUTTON(app->bat_btn), bat_box);
	gtk_widget_set_visible(app->bat_btn, FALSE);

	app->ctrl_btn = make_pill_button();
	gtk_widget_add_css_class(app->ctrl_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->ctrl_btn, PILL_H, PILL_H);
	app->ctrl_img = make_vector_icon(app, NULL, SVG_CONTROL_CENTER, 20, ICON_BAR_FG);
	gtk_button_set_child(GTK_BUTTON(app->ctrl_btn), app->ctrl_img);
	g_signal_connect(app->ctrl_btn, "clicked", G_CALLBACK(on_ctrl_center_clicked), app);

	app->draw_top_btn = make_pill_button();
	gtk_widget_add_css_class(app->draw_top_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->draw_top_btn, PILL_H, PILL_H);
	app->draw_top_img = make_vector_icon(app, NULL, SVG_DRAW_BOLD, 19, ICON_BAR_FG);
	gtk_button_set_child(GTK_BUTTON(app->draw_top_btn), app->draw_top_img);
	g_signal_connect(app->draw_top_btn, "clicked", G_CALLBACK(on_draw_top_clicked), app);

	app->power_btn = make_pill_button();
	gtk_widget_add_css_class(app->power_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->power_btn, PILL_H, PILL_H);
	app->pwr_img = make_vector_icon(app, NULL, SVG_PWR_BOLD, 19, ICON_BAR_FG);
	gtk_button_set_child(GTK_BUTTON(app->power_btn), app->pwr_img);
	g_signal_connect(app->power_btn, "clicked", G_CALLBACK(on_power_clicked), app);

	static const char *const SVG_WIDGETS_ICON =
		"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
		"stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>"
		"<rect x='3' y='3' width='7' height='7' rx='1.5'/>"
		"<rect x='14' y='3' width='7' height='7' rx='1.5'/>"
		"<rect x='3' y='14' width='7' height='7' rx='1.5'/>"
		"<rect x='14' y='14' width='7' height='7' rx='1.5'/></svg>";
	static const char *const SVG_CHART_ICON =
		"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
		"stroke='currentColor' stroke-width='2.2' stroke-linecap='round'>"
		"<path d='M5 20v-7'/><path d='M12 20V5'/><path d='M19 20v-10'/></svg>";
	static const char *const SVG_BT_ICON =
		"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
		"stroke='currentColor' stroke-width='2.1' stroke-linecap='round' stroke-linejoin='round'>"
		"<path d='M7 7l10 10-5 4V3l5 4L7 17'/></svg>";

	app->s2_widgets_btn = gtk_button_new();
	gtk_widget_add_css_class(app->s2_widgets_btn, "sb-s2-btn");
	gtk_button_set_child(GTK_BUTTON(app->s2_widgets_btn),
		make_vector_icon(app, NULL, SVG_WIDGETS_ICON, 17, ICON_ON_SURFACE));
	g_signal_connect(app->s2_widgets_btn, "clicked", G_CALLBACK(on_open_widget_editor_clicked), app);
	gtk_widget_set_visible(app->s2_widgets_btn, FALSE);

	app->s2_win_btn = make_pill_button();
	gtk_widget_add_css_class(app->s2_win_btn, "sb-pill-round");
	gtk_widget_set_size_request(app->s2_win_btn, PILL_H, PILL_H);
	gtk_button_set_child(GTK_BUTTON(app->s2_win_btn),
		make_vector_icon(app, NULL, SVG_CHART_ICON, 17, ICON_ON_SURFACE));
	g_signal_connect(app->s2_win_btn, "clicked", G_CALLBACK(on_s2_win_clicked), app);
	gtk_widget_set_visible(app->s2_win_btn, FALSE);

	app->s2_bt_btn = gtk_button_new();
	gtk_widget_add_css_class(app->s2_bt_btn, "sb-s2-chip-bt");
	gtk_widget_set_focus_on_click(app->s2_bt_btn, FALSE);
	GtkWidget *s2_bt_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_set_valign(s2_bt_box, GTK_ALIGN_CENTER);
	app->s2_bt_img = make_vector_icon(app, NULL, SVG_BT_ICON, 14, ICON_DARK_CHIP);
	app->s2_bt_lbl = gtk_label_new(TR("蓝牙", "BT"));
	gtk_label_set_max_width_chars(GTK_LABEL(app->s2_bt_lbl), 10);
	gtk_label_set_ellipsize(GTK_LABEL(app->s2_bt_lbl), PANGO_ELLIPSIZE_END);
	gtk_box_append(GTK_BOX(s2_bt_box), app->s2_bt_img);
	gtk_box_append(GTK_BOX(s2_bt_box), app->s2_bt_lbl);
	gtk_button_set_child(GTK_BUTTON(app->s2_bt_btn), s2_bt_box);
	g_signal_connect(app->s2_bt_btn, "clicked", G_CALLBACK(on_bt_clicked), app);
	gtk_widget_set_visible(app->s2_bt_btn, FALSE);

	app->s2_pwr_btn = gtk_button_new();
	gtk_widget_add_css_class(app->s2_pwr_btn, "sb-s2-pwr");
	gtk_widget_set_focus_on_click(app->s2_pwr_btn, FALSE);
	gtk_button_set_child(GTK_BUTTON(app->s2_pwr_btn),
		make_vector_icon(app, NULL, SVG_PWR_BOLD, 16, ICON_PRIMARY));
	g_signal_connect(app->s2_pwr_btn, "clicked", G_CALLBACK(on_power_clicked), app);
	gtk_widget_set_visible(app->s2_pwr_btn, FALSE);

	app->s2_right_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_widget_set_valign(app->s2_right_group, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(app->s2_right_group), app->s2_win_btn);
	gtk_box_append(GTK_BOX(app->s2_right_group), app->draw_top_btn);
	gtk_box_append(GTK_BOX(app->s2_right_group), app->ctrl_btn);
	gtk_box_append(GTK_BOX(app->s2_right_group), app->power_btn);

	app->s2_status_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_valign(app->s2_status_group, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(app->s2_status_group), app->wifi_btn);
	gtk_box_append(GTK_BOX(app->s2_status_group), app->s2_bt_btn);
	gtk_box_append(GTK_BOX(app->s2_status_group), app->vol_btn);
	gtk_box_append(GTK_BOX(app->s2_status_group), app->bat_btn);
	gtk_box_append(GTK_BOX(app->s2_status_group), app->s2_pwr_btn);

	gtk_box_append(GTK_BOX(right_box), app->s2_status_group);
	gtk_box_append(GTK_BOX(right_box), app->s2_right_group);

	app->bar_left_box = left_box;
	app->bar_center_box = center_box;
	app->bar_right_box = right_box;

	/* Style-2 rich media capsule: rounded-square cover + stacked title/sub + prev/play/next */
	app->s2_media_pill = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_add_css_class(app->s2_media_pill, "sb-s2-media");
	gtk_widget_set_size_request(app->s2_media_pill, -1, 38);
	gtk_widget_set_valign(app->s2_media_pill, GTK_ALIGN_CENTER);

	GtkWidget *s2_minfo_btn = gtk_button_new();
	gtk_widget_add_css_class(s2_minfo_btn, "sb-s2-media-info");
	gtk_widget_set_focus_on_click(s2_minfo_btn, FALSE);
	GtkWidget *s2_minfo_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7);
	gtk_widget_set_valign(s2_minfo_row, GTK_ALIGN_CENTER);
	GtkWidget *s2_cov_wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_size_request(s2_cov_wrap, 28, 28);
	gtk_widget_set_valign(s2_cov_wrap, GTK_ALIGN_CENTER);
	gtk_widget_set_overflow(s2_cov_wrap, GTK_OVERFLOW_HIDDEN);
	gtk_widget_add_css_class(s2_cov_wrap, "sb-s2-media-cover-wrap");
	app->s2_media_cover = gtk_image_new();
	gtk_image_set_pixel_size(GTK_IMAGE(app->s2_media_cover), 28);
	gtk_widget_set_size_request(app->s2_media_cover, 28, 28);
	gtk_widget_add_css_class(app->s2_media_cover, "sb-s2-media-cover");
	gtk_widget_set_visible(app->s2_media_cover, FALSE);
	gtk_box_append(GTK_BOX(s2_cov_wrap), app->s2_media_cover);
	GtkWidget *s2_mtxt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_valign(s2_mtxt, GTK_ALIGN_CENTER);
	app->s2_media_lbl = gtk_label_new(TR("暂无播放", "Idle"));
	gtk_label_set_max_width_chars(GTK_LABEL(app->s2_media_lbl), 16);
	gtk_label_set_ellipsize(GTK_LABEL(app->s2_media_lbl), PANGO_ELLIPSIZE_END);
	gtk_widget_set_halign(app->s2_media_lbl, GTK_ALIGN_START);
	gtk_widget_add_css_class(app->s2_media_lbl, "sb-s2-media-title");
	app->s2_media_sub_lbl = gtk_label_new(TR("已暂停", "Paused"));
	gtk_label_set_max_width_chars(GTK_LABEL(app->s2_media_sub_lbl), 16);
	gtk_label_set_ellipsize(GTK_LABEL(app->s2_media_sub_lbl), PANGO_ELLIPSIZE_END);
	gtk_widget_set_halign(app->s2_media_sub_lbl, GTK_ALIGN_START);
	gtk_widget_add_css_class(app->s2_media_sub_lbl, "sb-s2-media-sub");
	gtk_box_append(GTK_BOX(s2_mtxt), app->s2_media_lbl);
	gtk_box_append(GTK_BOX(s2_mtxt), app->s2_media_sub_lbl);
	gtk_box_append(GTK_BOX(s2_minfo_row), s2_cov_wrap);
	gtk_box_append(GTK_BOX(s2_minfo_row), s2_mtxt);
	gtk_button_set_child(GTK_BUTTON(s2_minfo_btn), s2_minfo_row);
	g_signal_connect(s2_minfo_btn, "clicked", G_CALLBACK(on_media_clicked), app);

	/* Minimal media capsule: cover + title/status only (no inline prev/play/next buttons) */
	app->s2_media_play_btn = NULL;
	gtk_box_append(GTK_BOX(app->s2_media_pill), s2_minfo_btn);
	gtk_widget_set_visible(app->s2_media_pill, FALSE);

	/* Style-2 combined center capsule: stacked time/date + weather temp */
	app->s2_center_btn = gtk_button_new();
	gtk_widget_add_css_class(app->s2_center_btn, "sb-s2-center");
	gtk_widget_set_size_request(app->s2_center_btn, -1, 38);
	gtk_widget_set_focus_on_click(app->s2_center_btn, FALSE);
	GtkWidget *s2_crow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
	gtk_widget_set_halign(s2_crow, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(s2_crow, GTK_ALIGN_CENTER);
	GtkWidget *s2_dtcol = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_valign(s2_dtcol, GTK_ALIGN_CENTER);
	app->s2_time_lbl = gtk_label_new("--:--:--");
	gtk_widget_add_css_class(app->s2_time_lbl, "sb-s2-time");
	gtk_widget_set_halign(app->s2_time_lbl, GTK_ALIGN_START);
	app->s2_date_lbl = gtk_label_new("--");
	gtk_widget_add_css_class(app->s2_date_lbl, "sb-s2-date");
	gtk_widget_set_halign(app->s2_date_lbl, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(s2_dtcol), app->s2_time_lbl);
	gtk_box_append(GTK_BOX(s2_dtcol), app->s2_date_lbl);
	app->s2_weather_lbl = gtk_label_new("☁ --°C");
	gtk_widget_add_css_class(app->s2_weather_lbl, "sb-s2-weather");
	gtk_box_append(GTK_BOX(s2_crow), s2_dtcol);
	gtk_box_append(GTK_BOX(s2_crow), app->s2_weather_lbl);
	gtk_button_set_child(GTK_BUTTON(app->s2_center_btn), s2_crow);
	g_signal_connect(app->s2_center_btn, "clicked", G_CALLBACK(on_clock_clicked), app);
	gtk_widget_set_visible(app->s2_center_btn, FALSE);

	/* Single Dynamic Island — Floating Capsule + Material You Hover Glow Marquee */
	app->notch_wrap = gtk_overlay_new();
	gtk_widget_set_valign(app->notch_wrap, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(app->notch_wrap, FALSE);

	app->notch_btn = gtk_button_new();
	gtk_widget_add_css_class(app->notch_btn, "sb-notch-pill");
	gtk_widget_set_valign(app->notch_btn, GTK_ALIGN_CENTER);
	app->notch_lbl = gtk_label_new("--:--");
	gtk_button_set_child(GTK_BUTTON(app->notch_btn), app->notch_lbl);
	g_signal_connect(app->notch_btn, "clicked", G_CALLBACK(on_notch_clicked), app);

	GtkEventController *nmot = gtk_event_controller_motion_new();
	g_signal_connect(nmot, "enter", G_CALLBACK(on_notch_enter), app);
	g_signal_connect(nmot, "leave", G_CALLBACK(on_notch_leave), app);
	gtk_widget_add_controller(app->notch_btn, nmot);

	app->notch_glow_area = gtk_drawing_area_new();
	gtk_widget_set_can_target(app->notch_glow_area, FALSE);
	gtk_widget_set_hexpand(app->notch_glow_area, TRUE);
	gtk_widget_set_vexpand(app->notch_glow_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->notch_glow_area),
		on_notch_glow_draw, app, NULL);

	gtk_overlay_set_child(GTK_OVERLAY(app->notch_wrap), app->notch_btn);
	gtk_overlay_add_overlay(GTK_OVERLAY(app->notch_wrap), app->notch_glow_area);

	gtk_box_append(GTK_BOX(left_box), app->s2_media_pill);
	gtk_box_append(GTK_BOX(center_box), app->s2_center_btn);
	gtk_box_append(GTK_BOX(center_box), app->notch_wrap);
	gtk_box_prepend(GTK_BOX(right_box), app->s2_widgets_btn);

	gtk_center_box_set_start_widget(GTK_CENTER_BOX(app->bar_root), left_box);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(app->bar_root), center_box);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(app->bar_root), right_box);
	GtkGesture *bar_empty_click = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(bar_empty_click), 0);
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(bar_empty_click), GTK_PHASE_BUBBLE);
	g_signal_connect(bar_empty_click, "pressed", G_CALLBACK(on_bar_root_pressed), app);
	gtk_widget_add_controller(app->bar_root, GTK_EVENT_CONTROLLER(bar_empty_click));
	gtk_window_set_child(GTK_WINDOW(app->bar_win), app->bar_root);

	/* 2. Dynamic Island overlay (non-homogeneous GtkStack prevents horizontal clipping!) */
	app->island_win = gtk_application_window_new(gtk_app);
	gtk_window_set_decorated(GTK_WINDOW(app->island_win), FALSE);
	gtk_window_set_hide_on_close(GTK_WINDOW(app->island_win), TRUE);
	gtk_window_set_title(GTK_WINDOW(app->island_win), "__tiny_niri_island__");
	gtk_window_set_default_size(GTK_WINDOW(app->island_win), 1280, 670);
	gtk_widget_add_css_class(app->island_win, "di-overlay-win");

	app->island_fixed = gtk_fixed_new();
	app->island_bg_area = gtk_drawing_area_new();
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->island_bg_area),
		on_island_bg_draw, app, NULL);

	app->island_stack = gtk_stack_new();
	gtk_stack_set_hhomogeneous(GTK_STACK(app->island_stack), FALSE);
	gtk_stack_set_vhomogeneous(GTK_STACK(app->island_stack), FALSE);
	gtk_stack_set_transition_type(GTK_STACK(app->island_stack),
		GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(app->island_stack), 105);
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_launcher_page(app), "launcher");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_connect_page(app), "connect");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_audio_page(app), "audio");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_media_page(app), "media");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_clock_page(app), "clock");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_home_page(app), "home");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_windows_page(app), "windows");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_power_page(app), "power");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_wallpaper_page(app), "wallpaper");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_single_hub_page(app), "singlehub");

	/* Shared top navigation bar for Single Dynamic Island (embeds Wi-Fi/BT, Windows, Wallpaper, Settings, Power in the same UI) */
	GtkWidget *isl_shell = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(isl_shell, TRUE);
	gtk_widget_set_vexpand(isl_shell, TRUE);

	app->hub_global_tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(app->hub_global_tabs, "hub-tabs-bar");
	gtk_widget_set_margin_start(app->hub_global_tabs, 16);
	gtk_widget_set_margin_end(app->hub_global_tabs, 16);
	gtk_widget_set_margin_top(app->hub_global_tabs, 12);
	gtk_widget_set_margin_bottom(app->hub_global_tabs, 2);

	GtkWidget *g_tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_set_homogeneous(GTK_BOX(g_tabs), TRUE);
	gtk_widget_set_hexpand(g_tabs, TRUE);
	const char *gtlbls[4] = {
		TR("仪表盘", "Dashboard"),
		TR("媒体", "Media"),
		TR("性能", "Performance"),
		TR("天气", "Weather"),
	};
	for (int i = 0; i < 4; i++) {
		GtkWidget *b = gtk_button_new_with_label(gtlbls[i]);
		gtk_widget_add_css_class(b, "hub-tab-btn");
		if (i == 0) gtk_widget_add_css_class(b, "hub-tab-active");
		g_object_set_data(G_OBJECT(b), "hub-tab", GINT_TO_POINTER(i));
		g_signal_connect(b, "clicked", G_CALLBACK(on_hub_tab_clicked), app);
		app->hub_g_tab_btns[i] = b;
		gtk_box_append(GTK_BOX(g_tabs), b);
	}

	app->hub_g_conn_btn = gtk_button_new();
	gtk_widget_add_css_class(app->hub_g_conn_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(app->hub_g_conn_btn, TR("Wi-Fi 与蓝牙", "Wi-Fi & Bluetooth"));
	gtk_button_set_child(GTK_BUTTON(app->hub_g_conn_btn),
		make_vector_icon(app, NULL, SVG_WIFI_BOLD, 16, ICON_ON_SURFACE));
	g_signal_connect(app->hub_g_conn_btn, "clicked", G_CALLBACK(on_hub_connect_clicked), app);

	app->hub_g_vol_btn = gtk_button_new();
	gtk_widget_add_css_class(app->hub_g_vol_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(app->hub_g_vol_btn, TR("音量", "Volume"));
	gtk_button_set_child(GTK_BUTTON(app->hub_g_vol_btn),
		make_vector_icon(app, NULL, SVG_VOL, 16, ICON_ON_SURFACE));
	g_signal_connect(app->hub_g_vol_btn, "clicked", G_CALLBACK(on_hub_audio_clicked), app);

	app->hub_g_win_btn = gtk_button_new();
	gtk_widget_add_css_class(app->hub_g_win_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(app->hub_g_win_btn, TR("窗口管理", "Windows"));
	gtk_button_set_child(GTK_BUTTON(app->hub_g_win_btn),
		make_vector_icon(app, NULL, SVG_WINDOWS, 16, ICON_ON_SURFACE));
	g_signal_connect(app->hub_g_win_btn, "clicked", G_CALLBACK(on_hub_windows_clicked), app);

	app->hub_g_wp_btn = gtk_button_new();
	gtk_widget_add_css_class(app->hub_g_wp_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(app->hub_g_wp_btn, TR("壁纸", "Wallpaper"));
	gtk_button_set_child(GTK_BUTTON(app->hub_g_wp_btn),
		make_vector_icon(app, NULL, SVG_WP_BOLD, 16, ICON_ON_SURFACE));
	g_signal_connect(app->hub_g_wp_btn, "clicked", G_CALLBACK(on_hub_wallpaper_clicked), app);

	app->hub_g_set_btn = gtk_button_new();
	gtk_widget_add_css_class(app->hub_g_set_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(app->hub_g_set_btn, TR("设置", "Settings"));
	gtk_button_set_child(GTK_BUTTON(app->hub_g_set_btn),
		make_vector_icon(app, NULL, SVG_CONTROL_CENTER, 16, ICON_ON_SURFACE));
	g_signal_connect(app->hub_g_set_btn, "clicked", G_CALLBACK(on_hub_settings_clicked), app);

	app->hub_g_pwr_btn = gtk_button_new();
	gtk_widget_add_css_class(app->hub_g_pwr_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(app->hub_g_pwr_btn, TR("电源", "Power"));
	gtk_button_set_child(GTK_BUTTON(app->hub_g_pwr_btn),
		make_vector_icon(app, NULL, SVG_PWR_BOLD, 16, ICON_ON_SURFACE));
	g_signal_connect(app->hub_g_pwr_btn, "clicked", G_CALLBACK(on_hub_power_clicked), app);

	gtk_box_append(GTK_BOX(app->hub_global_tabs), g_tabs);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_conn_btn);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_vol_btn);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_win_btn);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_wp_btn);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_set_btn);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_pwr_btn);
	gtk_widget_set_visible(app->hub_global_tabs, FALSE);

	gtk_widget_set_vexpand(app->island_stack, TRUE);
	gtk_box_append(GTK_BOX(isl_shell), app->hub_global_tabs);
	gtk_box_append(GTK_BOX(isl_shell), app->island_stack);

	app->island_card = tiny_morph_bin_new(isl_shell);
	gtk_widget_add_css_class(app->island_card, "di-card-shell");

	gtk_fixed_put(GTK_FIXED(app->island_fixed), app->island_bg_area, 0, 0);
	gtk_fixed_put(GTK_FIXED(app->island_fixed), app->island_card, 0, 0);
	gtk_window_set_child(GTK_WINDOW(app->island_win), app->island_fixed);

	GtkEventController *isl_key = gtk_event_controller_key_new();
	g_signal_connect(isl_key, "key-pressed", G_CALLBACK(on_island_key_pressed), app);
	gtk_widget_add_controller(app->island_win, isl_key);

	/* 3. Desktop Right-Click Win11 Menu */
	app->menu_win = gtk_application_window_new(gtk_app);
	gtk_window_set_decorated(GTK_WINDOW(app->menu_win), FALSE);
	gtk_window_set_hide_on_close(GTK_WINDOW(app->menu_win), TRUE);
	gtk_window_set_title(GTK_WINDOW(app->menu_win), "__tiny_niri_menu__");
	gtk_window_set_default_size(GTK_WINDOW(app->menu_win), 1280, 670);
	gtk_widget_add_css_class(app->menu_win, "di-overlay-win");

	app->menu_fixed = gtk_fixed_new();
	app->menu_bg_area = gtk_drawing_area_new();
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->menu_bg_area),
		on_menu_bg_draw, app, NULL);

	app->menu_card = build_desktop_menu_card(app);
	gtk_widget_add_css_class(app->menu_card, "di-card-shell");
	gtk_widget_set_overflow(app->menu_card, GTK_OVERFLOW_HIDDEN);

	gtk_fixed_put(GTK_FIXED(app->menu_fixed), app->menu_bg_area, 0, 0);
	gtk_fixed_put(GTK_FIXED(app->menu_fixed), app->menu_card, 0, 0);
	gtk_window_set_child(GTK_WINDOW(app->menu_win), app->menu_fixed);

	GtkEventController *menu_key = gtk_event_controller_key_new();
	g_signal_connect(menu_key, "key-pressed", G_CALLBACK(on_menu_key_pressed), app);
	gtk_widget_add_controller(app->menu_win, menu_key);

	app->draw_win = gtk_application_window_new(gtk_app);
	gtk_window_set_decorated(GTK_WINDOW(app->draw_win), FALSE);
	gtk_window_set_hide_on_close(GTK_WINDOW(app->draw_win), TRUE);
	gtk_window_set_title(GTK_WINDOW(app->draw_win), "__tiny_niri_draw__");
	gtk_window_set_default_size(GTK_WINDOW(app->draw_win), 1280, 670);
	gtk_widget_add_css_class(app->draw_win, "di-overlay-win");
	app->draw_fixed = gtk_fixed_new();
	app->draw_card = build_draw_card(app);
	gtk_widget_add_css_class(app->draw_card, "di-card-shell");
	gtk_fixed_put(GTK_FIXED(app->draw_fixed), app->draw_card, 6, 280);
	gtk_window_set_child(GTK_WINDOW(app->draw_win), app->draw_fixed);
	app->draw_x = app->draw_tx = 6.0;
	app->draw_y = app->draw_ty = 280.0;
	app->draw_w = app->draw_tw = 24.0;
	app->draw_h = app->draw_th = 96.0;
	gtk_widget_set_visible(app->draw_card, FALSE);
	gtk_widget_set_visible(app->draw_win, TRUE);
	gtk_window_present(GTK_WINDOW(app->draw_win));
	sync_draw_widgets(app);

	app->hotkeys_win = gtk_application_window_new(gtk_app);
	gtk_window_set_decorated(GTK_WINDOW(app->hotkeys_win), FALSE);
	gtk_window_set_hide_on_close(GTK_WINDOW(app->hotkeys_win), TRUE);
	gtk_window_set_title(GTK_WINDOW(app->hotkeys_win), "__tiny_niri_hotkeys__");
	gtk_window_set_default_size(GTK_WINDOW(app->hotkeys_win), 1280, 670);
	gtk_widget_add_css_class(app->hotkeys_win, "di-overlay-win");
	app->hotkeys_fixed = gtk_fixed_new();
	app->hotkeys_card = build_hotkeys_card(app);
	gtk_fixed_put(GTK_FIXED(app->hotkeys_fixed), app->hotkeys_card, 370, 65);
	gtk_window_set_child(GTK_WINDOW(app->hotkeys_win), app->hotkeys_fixed);

	GtkGesture *hk_click = gtk_gesture_click_new();
	g_signal_connect(hk_click, "pressed", G_CALLBACK(on_hotkeys_bg_pressed), app);
	gtk_widget_add_controller(app->hotkeys_win, GTK_EVENT_CONTROLLER(hk_click));

	GtkEventController *hk_key = gtk_event_controller_key_new();
	g_signal_connect(hk_key, "key-pressed", G_CALLBACK(on_hotkeys_key_pressed), app);
	gtk_widget_add_controller(app->hotkeys_win, hk_key);

	g_timeout_add(350, show_hotkeys_startup_cb, app);

	build_dock_window(app, gtk_app);
	usage_load(app);
	(void)build_widget_window;
	(void)on_open_widget_editor_clicked;

	connect_ipc(app);
	ipc_send(app, "GET_OUT\n");
	sync_dock_enabled_state(app);
	apply_bar_style(app);
	poll_ext_telemetry(app);
	fetch_weather_async(app, false);
	update_network_fallback(app);
	on_status_tick(app);
	g_timeout_add_seconds(1, on_status_tick, app);

	gtk_window_present(GTK_WINDOW(app->bar_win));
	if (app->prewarm_id == 0) {
		app->prewarm_id = g_idle_add(prewarm_launcher_icons_idle, app);
	}
}

static void on_shutdown(GtkApplication *gtk_app, gpointer user_data) {
	(void)gtk_app;
	struct bar_app *app = user_data;
	if (app->prewarm_id) {
		g_source_remove(app->prewarm_id);
		app->prewarm_id = 0;
	}
	g_clear_object(&app->active_dock_drag_src);
	g_clear_object(&app->css_provider);
	g_clear_object(&app->h_arch);
	g_clear_object(&app->h_bt);
	g_clear_object(&app->h_wifi);
	g_clear_object(&app->h_bat);
	g_clear_object(&app->h_search);
	g_clear_object(&app->h_hp);
	stop_media_eq_capture(app);
	g_clear_object(&app->h_power);
	g_clear_object(&app->h_play);
	g_clear_object(&app->h_pause);
	g_clear_object(&app->h_vol);
	g_clear_object(&app->h_mute);
	g_clear_object(&app->h_moon);
	g_clear_object(&app->h_sun);
	for (int i = 0; i < MAX_WORKSPACES; i++) {
		if (app->surf_ws_inactive[i]) {
			cairo_surface_destroy(app->surf_ws_inactive[i]);
			app->surf_ws_inactive[i] = NULL;
		}
		if (app->surf_ws_active[i]) {
			cairo_surface_destroy(app->surf_ws_active[i]);
			app->surf_ws_active[i] = NULL;
		}
	}
}

int main(int argc, char *argv[]) {
	signal(SIGPIPE, SIG_IGN);
	setenv("GDK_BACKEND", "wayland", 1);
	g_set_prgname("org.tinyniri.shell");

	struct bar_app app = {
		.num_workspaces = 1,
		.active_ws = 0,
		.hover_ws = -1,
		.bt_connected = true,
		.ipc_fd = -1,
		.eq_fd = -1,
	};
	for (int i = 0; i < EQ_BARS; i++) {
		app.eq_bars[i] = 0.16;
		app.eq_target[i] = 0.16;
	}
	resolve_assets_dir(&app);

	GtkApplication *gtk_app = gtk_application_new(
		"org.tinyniri.shell", G_APPLICATION_NON_UNIQUE);
	g_signal_connect(gtk_app, "activate", G_CALLBACK(on_activate), &app);
	g_signal_connect(gtk_app, "shutdown", G_CALLBACK(on_shutdown), &app);

	int status = g_application_run(G_APPLICATION(gtk_app), argc, argv);

	if (app.ipc_chan) g_io_channel_unref(app.ipc_chan);
	if (app.ipc_fd >= 0) close(app.ipc_fd);
	if (app.ipc_buf) g_string_free(app.ipc_buf, TRUE);
	if (app.pending_wins) g_ptr_array_free(app.pending_wins, TRUE);
	if (app.dock_pins) g_ptr_array_free(app.dock_pins, TRUE);
	g_free(app.dock_ctx_app_id);
	g_free(app.dock_ctx_win_id);
	g_free(app.last_wins_sig);
	g_object_unref(gtk_app);
	return status;
}