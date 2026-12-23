#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <cairo.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fontconfig/fontconfig.h>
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

/* Debug-only counters for KASUMI_DEBUG_PERF (see on_island_tick). */
guint64 sh70_dbg_child_snaps;
guint64 sh70_dbg_cache_hits;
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
	ISLAND_NOTIFY,
	ISLAND_DEVICE,
	ISLAND_CALL,
	ISLAND_PILL_PREVIEW,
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
	int bar_style;  /* 1 = single dynamic island */
	GtkWidget *home_back_btn;
	GtkWidget *disp_cur_lbl;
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
	gint64 isl_anim_t0_us;
	double isl_anim_t, isl_anim_e;
	double isl_fx, isl_fy, isl_fw, isl_fh, isl_fr;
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
	GtkWidget *net_eth_section;
	GtkWidget *net_eth_detail;
	GtkWidget *net_wifi_count_lbl;
	GtkWidget *net_wifi_pw_msg;
	GtkWidget *net_wifi_pw_scrim;
	GtkWidget *net_wifi_scan_btn;
	bool net_wifi_available;
	bool net_wifi_radio_on;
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
	cairo_surface_t *media_art_surf;
	int media_art_surf_w;
	int media_art_surf_h;
	char media_art_url[1024];
	char media_art_fallback_url[1024];
	char media_art_download_url[1024];
	guint media_art_gen;
	guint media_art_download_gen;
	char media_artist_str[128];
	char media_shuffle[16];
	char media_loop[16];
	bool media_seek_drag;

	/* Control Center Home & Telemetry History */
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

	bool media_playing;
	bool media_available;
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
	/* --- Dynamic Island Shell --- */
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

	/* Single Dynamic Island Hub */
	GtkWidget *hub_stack;
	GtkWidget *hub_tab_btns[5];
	GtkWidget *hub_global_tabs;
	GtkWidget *hub_g_tab_btns[5];
	GtkWidget *hub_g_conn_btn;
	GtkWidget *hub_g_vol_btn;
	GtkWidget *hub_g_win_btn;
	GtkWidget *hub_g_wp_btn;
	GtkWidget *hub_g_set_btn;
	GtkWidget *hub_g_pin_btn;
	GtkWidget *hub_g_pwr_btn;
	GtkWidget *hub_inner_tabs_row;
	int hub_active_tab;
	int hub_prev_tab;
	GtkWidget *hub_dash_area;
	GtkWidget *hub_media_area;
	GtkWidget *hub_media_ctrls;
	GtkWidget *hub_mixer_btn;
	GtkWidget *hub_queue_btn;
	GtkWidget *hub_lyrics_btn;
	GtkWidget *hub_chips;
	GtkWidget *hub_clock_chip;
	GtkWidget *hub_time_chip;
	GtkWidget *hub_pin_chip;
	GtkWidget *hub_back_chip;
	GtkWidget *hub_shuffle_btn;
	GtkWidget *hub_loop_btn;
	GtkWidget *hub_play_btn;
	GtkWidget *hub_time_area;
	GtkWidget *hub_perf_area;
	GtkWidget *hub_weather_area;
	/* Notification surface (org.freedesktop.Notifications) */
	GPtrArray *notifications;
	guint32 next_notif_id;
	guint32 shown_notif_id;
	GDBusConnection *notif_conn;
	guint notif_reg_id;
	guint notif_bus_id;
	bool notif_server_ready;
	bool notif_name_owned;
	bool notif_current_has_reply;
	bool notif_prev_opened_by_hover;
	enum island_page notif_prev_page;
	GtkWidget *notify_page;
	GtkWidget *notify_icon;
	GtkWidget *notify_app_lbl;
	GtkWidget *notify_sum_lbl;
	GtkWidget *notify_body_lbl;
	GtkWidget *notify_time_lbl;
	GtkWidget *notify_actions_box;
	GtkWidget *notify_reply_box;
	GtkWidget *notify_reply_entry;
	GtkWidget *notify_reply_send;
	/* Privacy device events (microphone / camera on/off cards) */
	GPtrArray *device_events;
	bool device_event_active;
	int device_event_type;
	bool device_event_on;
	gint64 device_event_until_us;
	enum island_page device_prev_page;
	bool device_prev_opened_by_hover;
	GtkWidget *device_page;
	/* Incoming calls */
	bool call_ringing;
	bool call_answering;
	bool call_active;
	bool call_dismissed;
	guint32 call_notif_id;
	char call_app[96];
	char call_title[200];
	char call_accept_id[160];
	char call_decline_id[160];
	gint64 call_start_us;
	gint64 call_ring_deadline;
	gint64 call_connect_deadline;
	enum island_page call_prev_page;
	bool call_prev_opened_by_hover;
	double call_phase;
	gint64 call_last_us;
	guint call_tick_id;
	GtkWidget *call_page;
	/* Dynamic Island v69 overhaul state */
	GtkWidget *notch_pill_area;
	GtkWidget *pill_preview_area;
	bool island_page_clip;
	bool island_pinned;
	bool island_minimal_mode;
	double pill_cur_w;
	double pill_cur_h;
	double pill_vel_w;
	double pill_vel_h;
	double pill_hover_t;
	double pill_min_clock_a;
	int bar_cur_h;
	GtkWidget *hub_wp_chip;
	/* Dynamic Island interaction (reference: hoverToOpen / compactMediaControls) */
	bool island_hover_open;
	bool island_compact_controls;
	bool island_hovering;
	bool island_opened_by_hover;
	guint island_leave_timeout;
	bool island_fs_hidden;
	double notch_pointer_x;
	double notch_pointer_y;
	bool notch_pointer_inside;
	/* Collapsed pill indicators */
	int battery_pct;
	bool battery_charging;
	bool mic_active;
	bool camera_active;
	bool privacy_busy;
	char di_clk_prev[16];
	char di_clk_curr[16];
	double di_clk_roll[6];
	double di_shimmer_phase;
	double di_meter_val[3];
	double di_meter_tgt[3];
	int cur_brt_pct;
	int cur_mic_pct;
	bool cur_mic_muted;
	int di_meter_drag_idx;
	gint64 di_meter_last_cmd_us;
	double di_meter_rx;
	double di_meter_ry;
	double di_meter_rw;
	double di_meter_rh;
	int di_time_mode;
	bool di_timer_running;
	double di_timer_total_sec;
	double di_timer_rem_sec;
	bool di_timer_alert;
	bool di_sw_running;
	double di_sw_elapsed_sec;
	bool di_focus_running;
	double di_focus_total_sec;
	double di_focus_rem_sec;
	bool di_alarm_enabled;
	int di_alarm_hour;
	int di_alarm_min;
	int di_alarm_last_fired_min;
	double di_alert_pulse;
	gint64 di_last_time_tick_us;
	GtkWidget *hub_source_lbl;
	guint hub_anim_tick;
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
	} clk_orbit;
	double media_pos_sec;
	double media_len_sec;
	char media_player_name[64];
	gint64 media_act_grace_us;
	char media_album_str[128];
	/* Per-app volume mixer and play queue */
	GPtrArray *app_streams;
	bool mixer_busy;
	int media_panel_mode; /* 0 media, 1 mixer, 2 queue */
	int mixer_drag_row;
	gint64 mixer_last_cmd_us;
	GPtrArray *queue_tracks;
	bool queue_supported;
	bool queue_loaded;
	bool queue_busy;
	gint64 queue_last_poll_us;
	/* Synced lyrics (LRCLIB, cached under ~/.cache/kasumi/lyrics) */
	struct lyric_line *lyric_lines;
	int lyric_count;
	bool lyric_synced;
	bool lyric_loading;
	bool lyric_available;
	bool show_lyrics;
	bool media_lyrics_enabled;
	bool lyric_curl_busy;
	bool lyric_retry_pending;
	char lyric_key[512];
	char lyric_fetch_key[512];
	char lyric_cache_path[512];
	GSubprocess *lyric_proc;
	guint lyric_timeout_id;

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

	/* Wi-Fi / Bluetooth status */
	char wifi_ssid_cur[128];
	char wifi_ip[48];
	char bt_dev_cur[128];
	char bt_mac[48];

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

	/* Reference-style Settings surface */
	GtkWidget *home_stack;
	GtkWidget *home_nav;
	GtkWidget *home_about_card;
	GtkWidget *about_v100_badge;
	double about_v100_sweep;
	guint about_v100_tick;
	gint64 about_v100_start_us;
	GtkWidget *home_title_lbl;
	GtkWidget *home_sub_lbl;
	GtkWidget *home_compact_sw_a;
	GtkWidget *home_compact_sw_b;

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
static void append_ref_card_css(GString *css, const struct bar_app *app, const struct m3_palette *m);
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
static void on_style2_clock_draw(cairo_t *cr, int w, int h, struct bar_app *app);
static void on_clock_orbit_drag_begin(GtkGestureDrag *g, double x, double y, gpointer data);
static void on_clock_orbit_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer data);
static void on_clock_orbit_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer data);
static gboolean on_clock_orbit_scroll(GtkEventControllerScroll *ctrl, double dx, double dy, gpointer data);
static void on_home_back_clicked(GtkButton *btn, gpointer data);
static void on_notch_clicked(GtkButton *btn, gpointer data);
static void on_hub_wallpaper_clicked(GtkButton *btn, gpointer data);
static void on_media_prev_clicked(GtkButton *btn, gpointer user_data);
static void on_media_playpause_clicked(GtkButton *btn, gpointer user_data);
static void on_media_next_clicked(GtkButton *btn, gpointer user_data);
static bool di_pill_compact_mode(const struct bar_app *app);
static int di_pill_preview_width(const struct bar_app *app);
static int di_pill_target_width(const struct bar_app *app);
static int di_pill_target_height(const struct bar_app *app);
static GtkWidget *build_pill_preview_page(struct bar_app *app);
static bool di_pill_is_minimal_compact(const struct bar_app *app);
static void sync_bar_win_height(struct bar_app *app, int target_h);
static void sync_bar_input_region(struct bar_app *app);
static double di_pill_indicator_width(const struct bar_app *app);
static void ref_chip_set_active(GtkWidget *w, bool on);
static void poll_privacy_activity(struct bar_app *app);
static void notifications_dismiss_current(struct bar_app *app);
static void island_schedule_leave(struct bar_app *app);
static void device_event_push(struct bar_app *app, int type, bool on);
static void device_events_cancel(struct bar_app *app);
static void device_event_dismiss_current(struct bar_app *app);
static void on_device_card_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h,
		gpointer data);
static void hub_media_panel_sync(struct bar_app *app);
static void hub_apply_view(struct bar_app *app, int idx);
struct kasumi_notif;
static void on_call_card_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h,
		gpointer data);
static bool call_is_ongoing(struct bar_app *app);
static bool call_card_visible(struct bar_app *app);
static bool call_try_start_from_notification(struct bar_app *app, struct kasumi_notif *n);
static void call_update_pipewire(struct bar_app *app, const char *app_name);
static void call_tick(struct bar_app *app);
static void call_dismiss_card(struct bar_app *app);
static void media_modes_sync_buttons(struct bar_app *app);
static void on_shuffle_clicked(GtkButton *btn, gpointer data);
static void on_loop_clicked(GtkButton *btn, gpointer data);
static void on_open_widget_editor_clicked(GtkButton *btn, gpointer data);
static void apply_bar_style(struct bar_app *app);
static GtkWidget *build_single_hub_page(struct bar_app *app);
static GtkWidget *ref_icon_tile(const char *glyph, const char *tile_css, int size);
static GtkWidget *conn_make_empty(const char *icon, const char *title, const char *detail);
static GtkWidget *conn_make_badge(const char *text);
static void update_network_fallback(struct bar_app *app);
static cairo_surface_t *media_art_surface_get(struct bar_app *app);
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
	if (false) {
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
		".sb-root { margin: %s; padding: 0 6px; background-image: none; background-color: %s; border: none; border-width: 0; border-style: none; border-image: none; box-shadow: none; outline: none; border-radius: %dpx; font-family: 'Bricolage Grotesque', 'JetBrainsMono Nerd Font', 'Source Han Sans CN', 'Adwaita Sans', sans-serif; font-size: 13.5px; color: %s; transition: background-color 240ms ease, color 340ms ease; }\n"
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
		".di-card-shell { background: transparent; font-family: 'Bricolage Grotesque', 'Source Han Sans CN', 'Adwaita Sans', sans-serif; color: %s; transition: color 340ms ease; }\n"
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
		".hk-card { background-color: rgba(17, 17, 17, 0.94); border: 1px solid rgba(255, 255, 255, 0.14); border-radius: 14px; padding: 14px 22px; box-shadow: 0 18px 48px rgba(0, 0, 0, 0.45); }\n"
		".hk-title { font-size: 14px; font-weight: 700; color: #f2f2f2; margin-bottom: 6px; }\n"
		".hk-key { font-family: 'JetBrainsMono Nerd Font', 'JetBrains Mono', monospace; font-size: 12.5px; color: #e6e6e6; min-width: 195px; }\n"
		".hk-desc { font-size: 12.5px; color: #d8d8d8; }\n"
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
		(false) ? "4px 0 2px 0" : "0",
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

	append_v2_theme_css(css, app, m);
	append_ref_card_css(css, app, m);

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
		rgb = bar_fg_rgb;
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
static void tiny_morph_bin_set_content_clip(GtkWidget *w, bool clip);

static void queue_theme_redraws(struct bar_app *app) {
	if (app->ws_area) gtk_widget_queue_draw(app->ws_area);
	if (app->island_card) {
		static const double di_oled_bg[3] = { 0.055, 0.055, 0.060 };
		bool di_oled = (app->bar_style == 1 &&
			(app->island_page == ISLAND_SINGLE_HUB || app->island_page == ISLAND_PILL_PREVIEW ||
			 app->island_page == ISLAND_NOTIFY || app->island_page == ISLAND_DEVICE ||
			 app->island_page == ISLAND_CALL || app->island_page == ISLAND_HOME ||
			 app->island_page == ISLAND_NETWORK || app->island_page == ISLAND_BLUETOOTH ||
			 app->island_page == ISLAND_WALLPAPER));
		tiny_morph_bin_set_bg(app->island_card, di_oled ? di_oled_bg : app->m3.surface,
			(di_oled ? 0.985 : ((app->island_page == ISLAND_LAUNCHER ||
				app->island_page == ISLAND_WALLPAPER) ? 0.84 : 0.97)) * app->isl_alpha);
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

static void on_island_entry_focus_enter(GtkEventControllerFocus *ctrl, gpointer user_data) {
	(void)ctrl;
	struct bar_app *app = user_data;
	ipc_send(app, "FOCUS_ISLAND\n");
}

static void island_entry_watch_focus(struct bar_app *app, GtkWidget *entry) {
	GtkEventController *fc = gtk_event_controller_focus_new();
	g_signal_connect(fc, "enter", G_CALLBACK(on_island_entry_focus_enter), app);
	gtk_widget_add_controller(entry, fc);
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
	bool is_s2 = false;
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
	bool content_clip;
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
	extern guint64 sh70_dbg_child_snaps, sh70_dbg_cache_hits;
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
			sh70_dbg_child_snaps++;
			g_clear_pointer(&self->cached_child_node, gsk_render_node_unref);
			gtk_widget_snapshot_child(widget, self->child, snapshot);
		} else {
			gtk_snapshot_save(snapshot);
			if (!is_unit) {
				float dx, dy;
				if (self->content_clip) {
					/* Page-to-page changes keep the new page at 1:1
					 * and let the card reveal it; scaling the whole
					 * panel from 50-80% was the "detached" morph. */
					/* Growing: anchor top-left so the sidebar/header
					 * stay visible while the card is smaller. Shrinking:
					 * centre the smaller page so the card closes around
					 * it instead of leaving a lopsided empty area. */
					/* Always keep content centered uniformly so reversing or switching panels never jumps anchor. */
					dx = ((float)w - (float)cw) * 0.5f;
					dy = ((float)h - (float)ch) * 0.5f;
				} else {
					dx = ((float)w - (float)cw * sc) * 0.5f;
					dy = ((float)h - (float)ch * sc) * 0.5f;
				}
				gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(dx, dy));
				if (!self->content_clip) gtk_snapshot_scale(snapshot, sc, sc);
			}
			if (!is_opaque) {
				gtk_snapshot_push_opacity(snapshot, self->content_alpha);
			}
			if (self->node_cache_allowed) {
				if (!self->cached_child_node) {
					sh70_dbg_child_snaps++;
					GtkSnapshot *csnap = gtk_snapshot_new();
					gtk_widget_snapshot_child(widget, self->child, csnap);
					self->cached_child_node = gtk_snapshot_free_to_node(csnap);
				}
				if (self->cached_child_node) {
					sh70_dbg_cache_hits++;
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
	self->content_clip = false;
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

static void tiny_morph_bin_set_content_clip(GtkWidget *w, bool clip) {
	if (!w) return;
	TinyMorphBin *self = (TinyMorphBin *)w;
	if (self->content_clip == clip) return;
	self->content_clip = clip;
	g_clear_pointer(&self->cached_child_node, gsk_render_node_unref);
	gtk_widget_queue_draw(w);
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
	/* Normalized progress smoothstep helpers so fade/handoff never pop on wide aspect ratios. */
	double anim_t = clamp_d(app->isl_anim_t, 0.0, 1.0);
	double anim_e = clamp_d(app->isl_anim_e, 0.0, 1.0);
	bool closing = (app->island_phase == ANIM_CLOSING);
	bool preview_closing = (closing && app->island_page == ISLAND_PILL_PREVIEW);
	double close_fade = 1.0, close_content = 1.0, pill_a = 0.0;
	if (preview_closing) {
		/* Keep preview content 1:1 and fade it out early while the capsule shrinks,
		 * then crossfade the centered mini pixel clock in smoothly (no crushed smear or flash). */
		double uc = clamp_d(anim_t / 0.32, 0.0, 1.0);
		close_content = (1.0 - uc * uc * (3.0 - 2.0 * uc));
		double uf = clamp_d((anim_t - 0.68) / 0.32, 0.0, 1.0);
		close_fade = 1.0 - (uf * uf * (3.0 - 2.0 * uf));
		double up = clamp_d((anim_t - 0.24) / 0.44, 0.0, 1.0);
		pill_a = up * up * (3.0 - 2.0 * up);
	} else if (closing) {
		/* Drive close crossfade from wall-clock anim_t so the cushioned spring
		 * undershoot/rebound remains fully visible before handing off to the bar pill. */
		double uc = clamp_d(anim_t / 0.40, 0.0, 1.0);
		close_content = (1.0 - uc * uc * (3.0 - 2.0 * uc));
		double uf = clamp_d((anim_t - 0.78) / 0.22, 0.0, 1.0);
		close_fade = 1.0 - (uf * uf * (3.0 - 2.0 * uf));
		double up = clamp_d((anim_t - 0.62) / 0.34, 0.0, 1.0);
		pill_a = up * up * (3.0 - 2.0 * up);
	}
	double content_alpha;
	if (app->island_phase == ANIM_OPEN) {
		content_alpha = app->isl_alpha;
	} else if (closing) {
		content_alpha = close_content * app->isl_alpha;
	} else if (app->island_page == ISLAND_PILL_PREVIEW) {
		double uo = clamp_d((anim_e - 0.08) / 0.46, 0.0, 1.0);
		content_alpha = uo * uo * (3.0 - 2.0 * uo) * app->isl_alpha;
	} else if (app->island_page_clip) {
		content_alpha = app->isl_alpha;
	} else {
		double uo = clamp_d((anim_e - 0.10) / 0.62, 0.0, 1.0);
		content_alpha = uo * uo * (3.0 - 2.0 * uo) * app->isl_alpha;
	}

	if (app->island_bg_area && gtk_widget_get_visible(app->island_bg_area)) {
		gtk_widget_set_visible(app->island_bg_area, FALSE);
	}
	static const double di_oled_bg[3] = { 0.055, 0.055, 0.060 };
	/* Unified OLED dark surface across Dynamic Island hub, preview, settings, wifi, wallpaper & cards. */
	bool di_oled = (app->bar_style == 1 &&
		(app->island_page == ISLAND_SINGLE_HUB || app->island_page == ISLAND_PILL_PREVIEW ||
		 app->island_page == ISLAND_NOTIFY ||
		 app->island_page == ISLAND_DEVICE || app->island_page == ISLAND_CALL ||
		 app->island_page == ISLAND_HOME || app->island_page == ISLAND_NETWORK ||
		 app->island_page == ISLAND_BLUETOOTH || app->island_page == ISLAND_WALLPAPER));
	double bg_alpha = (app->island_phase == ANIM_HIDDEN) ? 0.0
		: ((di_oled ? 0.985 : ((app->island_page == ISLAND_LAUNCHER || app->island_page == ISLAND_WALLPAPER) ? 0.84 : 0.97)) * app->isl_alpha * close_fade);
	tiny_morph_bin_set_bg(app->island_card, di_oled ? di_oled_bg : app->m3.surface, bg_alpha);
	/* No outer border: eliminates both the hover/card border and the collapse white-box artifact. */
	tiny_morph_bin_set_border(app->island_card, 0, 0, 0, 0, 0);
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
	/* While the overlay is visible it owns the pill; hiding the bar's own
	 * pill prevents its bright text bleeding through the 98.5% panel. */
	if (app->notch_btn) {
		double pill_opacity = (app->island_phase == ANIM_HIDDEN) ? 1.0
			: (closing ? pill_a : 0.0);
		gtk_widget_set_opacity(app->notch_btn, pill_opacity);
		if (closing && pill_a > 0.001 && app->notch_pill_area) {
			gtk_widget_queue_draw(app->notch_pill_area);
		}
		if (app->island_phase == ANIM_HIDDEN && app->notch_pill_area) {
			int tw = di_pill_target_width(app);
			int th = di_pill_target_height(app);
			bool min_c = di_pill_is_minimal_compact(app);
			app->pill_cur_w = (double)tw;
			app->pill_cur_h = (double)th;
			app->pill_vel_w = 0.0;
			app->pill_vel_h = 0.0;
			app->pill_hover_t = min_c ? 0.0 : 1.0;
			app->pill_min_clock_a = min_c ? 1.0 : 0.0;
			if (app->notch_btn) {
				if (min_c) gtk_widget_add_css_class(app->notch_btn, "sb-notch-minimal");
				else gtk_widget_remove_css_class(app->notch_btn, "sb-notch-minimal");
			}
			gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->notch_pill_area), tw);
			gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->notch_pill_area), th);
			sync_bar_win_height(app, app->island_minimal_mode ? 34 : 62);
			sync_bar_input_region(app);
			gtk_widget_queue_draw(app->notch_pill_area);
		}
	}
}

static gboolean on_island_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	static gint64 perf_t0 = 0;
	static int perf_frames = 0;
	static double perf_max_dt = 0.0;
	static double perf_first_dt = 0.0;
	static int perf_max_idx = 0;
	gint64 now_us = gdk_frame_clock_get_frame_time(clock);
	gint64 prev_tick_us = app->isl_last_us;
	gint64 nom_us = bar_nom_dt_us(app);
	app->isl_last_us = now_us;
	double real_dt = (prev_tick_us > 0) ? (double)(now_us - prev_tick_us) / 1000000.0
		: (double)nom_us / 1000000.0;
	/* Time-based morph: wall-clock duration (not frame count) keeps the panel
	 * opening/closing snappy even if a frame is slow. OutQuint opens in 340ms
	 * and closes in 260ms, matching the reference's feel. */
	if (app->isl_anim_t0_us == 0) app->isl_anim_t0_us = now_us;
	bool is_closing = (app->island_phase == ANIM_CLOSING);
	double dur = is_closing ? 0.56 : 0.62;
	/* Visual-QA helper: KASUMI_DEBUG_SLOW_ANIM=1 stretches the morph so a
	 * screenshot loop can inspect intermediate frames. */
	const char *slow_anim = g_getenv("KASUMI_DEBUG_SLOW_ANIM");
	if (slow_anim && slow_anim[0]) dur *= 4.545;
	double t = (double)(now_us - app->isl_anim_t0_us) / 1000000.0 / dur;
	if (t < 0.0) t = 0.0;
	if (t > 1.0) t = 1.0;
	double e;
	if (is_closing) {
		/* Cushioned liquid spring retraction (zeta=0.74, omega=8.2):
		 * brisk shrink -> gentle ~3% soft compression cushion -> smooth rebound settle. */
		const double zeta = 0.74;
		const double omega = 8.2;
		const double sq = sqrt(1.0 - zeta * zeta);
		const double wd = omega * sq;
		const double coef = zeta / sq;
		double c_end = 1.0 - exp(-zeta * omega) * (cos(wd) + coef * sin(wd));
		double raw = 1.0 - exp(-zeta * omega * t) * (cos(wd * t) + coef * sin(wd * t));
		e = (c_end > 1e-6) ? (raw / c_end) : t;
		if (t >= 1.0 - 1e-9) e = 1.0;
	} else {
		/* Silky liquid spring (zeta=0.91, omega=7.0), normalized to 1.0 at t=1 */
		const double zeta = 0.91;
		const double omega = 7.0;
		const double wd = omega * sqrt(1.0 - zeta * zeta);
		double c_end = 1.0 - exp(-zeta * omega) * (cos(wd) + (zeta / sqrt(1.0 - zeta * zeta)) * sin(wd));
		double raw = 1.0 - exp(-zeta * omega * t) * (cos(wd * t) + (zeta / sqrt(1.0 - zeta * zeta)) * sin(wd * t));
		e = (c_end > 1e-6) ? (raw / c_end) : t;
		if (t >= 1.0 - 1e-9) e = 1.0;
	}
	app->isl_anim_t = t;
	app->isl_anim_e = e;
	app->isl_x = app->isl_fx + (app->isl_tx - app->isl_fx) * e;
	app->isl_y = app->isl_fy + (app->isl_ty - app->isl_fy) * e;
	app->isl_w = app->isl_fw + (app->isl_tw - app->isl_fw) * e;
	app->isl_h = app->isl_fh + (app->isl_th - app->isl_fh) * e;
	app->isl_r = app->isl_fr + (app->isl_tr - app->isl_fr) * clamp_d(e, 0.0, 1.0);
	app->isl_vx = app->isl_vy = app->isl_vw = app->isl_vh = 0.0;
	if (app->isl_w < 40.0) app->isl_w = 40.0;
	if (app->isl_h < 22.0) app->isl_h = 22.0;

	/* Keep the overlay opaque while it shrinks; sync_island_widgets fades the
	 * card and crossfades the bar pill during the last part of the motion. */
	double target_a = 1.0;
	app->isl_alpha = target_a;

	sync_island_widgets(app);

	bool settled = (t >= 1.0 - 1e-9);

	if (settled) {
		if (perf_t0 && g_getenv("KASUMI_DEBUG_PERF")) {
			double ms = (double)(now_us - perf_t0) / 1000.0;
			g_printerr("ISLAND_PERF page=%d frames=%d total_ms=%.0f avg_fps=%.1f first_ms=%.0f max_frame_ms=%.0f max_idx=%d snaps=%llu cache=%llu\n",
				(int)app->island_page, perf_frames, ms,
				(ms > 0.0) ? (perf_frames * 1000.0 / ms) : 0.0,
				perf_first_dt * 1000.0, perf_max_dt * 1000.0, perf_max_idx,
				(unsigned long long)sh70_dbg_child_snaps,
				(unsigned long long)sh70_dbg_cache_hits);
		}
		perf_t0 = 0;
		perf_frames = 0;
		perf_max_dt = 0.0;
		perf_first_dt = 0.0;
		perf_max_idx = 0;
		app->isl_x = app->isl_tx;
		app->isl_y = app->isl_ty;
		app->isl_w = app->isl_tw;
		app->isl_h = app->isl_th;
		app->isl_r = app->isl_tr;
		app->isl_alpha = target_a;
		app->isl_vx = app->isl_vy = app->isl_vw = app->isl_vh = 0.0;
		app->isl_last_us = 0;
		app->isl_tick_id = 0;
		app->isl_anim_t = 1.0;
		app->isl_anim_e = 1.0;
		if (app->island_phase == ANIM_CLOSING) {
			app->island_phase = ANIM_HIDDEN;
			app->island_page = ISLAND_NONE;
			app->island_hovering = false;
			app->island_opened_by_hover = false;
			app->isl_alpha = 0.0;
			if (app->island_leave_timeout) {
				g_source_remove(app->island_leave_timeout);
				app->island_leave_timeout = 0;
			}
			gtk_widget_set_visible(app->island_win, FALSE);
			sync_island_widgets(app);
			if (!app->bar_glass) ipc_send(app, "ISLAND_BLUR 0\n");
			ipc_send(app, "RESTORE_FOCUS\n");
		} else {
			app->island_phase = ANIM_OPEN;
			sync_island_widgets(app);
		}
		return G_SOURCE_REMOVE;
	}
	if (g_getenv("KASUMI_DEBUG_PERF")) {
		if (!perf_t0) perf_t0 = now_us;
		if (perf_frames == 0) perf_first_dt = real_dt;
		perf_frames++;
		if (real_dt > perf_max_dt) { perf_max_dt = real_dt; perf_max_idx = perf_frames; }
	}
	(void)widget;
	return G_SOURCE_CONTINUE;
}

static void get_island_page_dims(enum island_page page, double *w, double *h) {
	switch (page) {
	case ISLAND_LAUNCHER:   *w = 340.0; *h = 440.0; break;
	case ISLAND_NETWORK:
	case ISLAND_BLUETOOTH:  *w = 780.0; *h = 324.0; break;
	case ISLAND_AUDIO:      *w = 328.0; *h = 152.0; break;
	case ISLAND_MEDIA:      *w = 368.0; *h = 168.0; break;
	case ISLAND_CLOCK:      *w = 800.0; *h = 356.0; break;
	case ISLAND_POWER:      *w = 560.0; *h = 128.0; break;
	case ISLAND_HOME:       *w = 780.0; *h = 324.0; break;
	case ISLAND_WALLPAPER:  *w = 740.0; *h = 490.0; break;
	case ISLAND_WINDOWS:    *w = 640.0; *h = 430.0; break;
	case ISLAND_SINGLE_HUB: *w = 780.0; *h = 324.0; break;
	case ISLAND_NOTIFY:     *w = 500.0; *h = 124.0; break;
	case ISLAND_DEVICE:     *w = 420.0; *h = 98.0; break;
	case ISLAND_CALL:         *w = 500.0; *h = 124.0; break;
	case ISLAND_PILL_PREVIEW: *w = 340.0; *h = 54.0;  break;
	default:                  *w = 320.0; *h = 220.0; break;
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
	case ISLAND_NOTIFY:     return "notify";
	case ISLAND_DEVICE:     return "device";
	case ISLAND_CALL:         return "call";
	case ISLAND_PILL_PREVIEW: return "pillpreview";
	default:                  return "launcher";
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
static void hide_wifi_pw_panel(struct bar_app *app);
static void set_wifi_status_msg(struct bar_app *app, const char *msg);
static void set_bt_status_msg(struct bar_app *app, const char *msg);
static void poll_async_status(struct bar_app *app);
static void populate_wallpaper_grid(struct bar_app *app);

static void hide_island(struct bar_app *app) {
	if (!app->island_win || app->island_phase == ANIM_HIDDEN ||
			app->island_phase == ANIM_CLOSING) {
		return;
	}
	hide_wifi_pw_panel(app);
	if (app->island_leave_timeout) {
		g_source_remove(app->island_leave_timeout);
		app->island_leave_timeout = 0;
	}
	app->island_opened_by_hover = false;
	int win_w = gtk_widget_get_width(app->bar_win);
	if (win_w < 640) win_w = 1280;
	double screen_w = (double)(win_w + 20);

	bool is_preview_close = (app->island_page == ISLAND_PILL_PREVIEW);
	app->island_phase = ANIM_CLOSING;
	app->island_page_clip = is_preview_close;
	sh70_dbg_child_snaps = 0;
	sh70_dbg_cache_hits = 0;
	tiny_morph_bin_set_content_clip(app->island_card, is_preview_close);
	app->isl_fx = app->isl_x;
	app->isl_fy = app->isl_y;
	app->isl_fw = app->isl_w;
	app->isl_fh = app->isl_h;
	app->isl_fr = app->isl_r;
	app->isl_anim_t0_us = 0;
	app->isl_anim_t = 0.0;
	app->isl_anim_e = 0.0;
	if (app->bar_style == 1) {
		app->isl_anchor_cx = screen_w * 0.5;
	}
	double cw = (app->bar_style == 1) ? (double)di_pill_target_width(app) : 144.0;
	double ch = (app->bar_style == 1) ? (double)di_pill_target_height(app) : 34.0;
	app->isl_tx = clamp_d(app->isl_anchor_cx - cw * 0.5, 12.0, screen_w - cw - 12.0);
	app->isl_ty = (app->bar_style == 1) ? (di_pill_is_minimal_compact(app) ? 4.0 : 8.0) : 2.0;
	app->isl_tw = cw;
	app->isl_th = ch;
	app->isl_tr = (app->bar_style == 1) ? fmin(20.0, ch * 0.5) : 17.0;
	/* Prepare the collapsed pill underneath: it fades in as the shrinking
	 * overlay reaches the same rect, so the close never passes through blank. */
	if (app->bar_style == 1) {
		app->pill_cur_w = cw;
		app->pill_cur_h = ch;
		app->pill_vel_w = 0.0;
		app->pill_vel_h = 0.0;
		bool min_c = di_pill_is_minimal_compact(app);
		app->pill_hover_t = min_c ? 0.0 : 1.0;
		app->pill_min_clock_a = min_c ? 1.0 : 0.0;
		if (app->notch_btn) {
			if (di_pill_is_minimal_compact(app)) {
				gtk_widget_add_css_class(app->notch_btn, "sb-notch-minimal");
			} else {
				gtk_widget_remove_css_class(app->notch_btn, "sb-notch-minimal");
			}
		}
		if (app->notch_pill_area) {
			gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->notch_pill_area), (int)lround(cw));
			gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->notch_pill_area), (int)lround(ch));
			gtk_widget_queue_draw(app->notch_pill_area);
		}
	}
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
		if (GTK_IS_BUTTON(w) || w == app->ws_area || w == app->media_eq_bar) {
			return;
		}
	}
	if (app->island_pinned && app->bar_style == 1) return;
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
			gtk_widget_remove_css_class(app->conn_seg_wifi, "conn-tab-active");
			gtk_widget_add_css_class(app->conn_seg_bt, "di-chip-active");
			gtk_widget_add_css_class(app->conn_seg_bt, "conn-tab-active");
		} else {
			gtk_widget_add_css_class(app->conn_seg_wifi, "di-chip-active");
			gtk_widget_add_css_class(app->conn_seg_wifi, "conn-tab-active");
			gtk_widget_remove_css_class(app->conn_seg_bt, "di-chip-active");
			gtk_widget_remove_css_class(app->conn_seg_bt, "conn-tab-active");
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

static bool island_is_large_panel(enum island_page p) {
	return p == ISLAND_SINGLE_HUB || p == ISLAND_NETWORK || p == ISLAND_BLUETOOTH ||
		p == ISLAND_HOME || p == ISLAND_WALLPAPER;
}

static void sync_hub_global_tabs(struct bar_app *app, enum island_page page) {
	if (!app || !app->hub_global_tabs) return;
	bool emb = is_hub_embedded_page(app, page);
	gtk_widget_set_visible(app->hub_global_tabs, emb);
	if (app->hub_inner_tabs_row) gtk_widget_set_visible(app->hub_inner_tabs_row, FALSE);
	if (!emb) return;
	for (int i = 0; i < 5; i++) {
		if (!app->hub_g_tab_btns[i]) continue;
		if (page == ISLAND_SINGLE_HUB && app->hub_active_tab == i)
			gtk_widget_add_css_class(app->hub_g_tab_btns[i], "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_tab_btns[i], "hub-tab-active");
	}
	if (app->hub_g_pin_btn) {
		if (app->island_pinned)
			gtk_widget_add_css_class(app->hub_g_pin_btn, "hub-tab-active");
		else
			gtk_widget_remove_css_class(app->hub_g_pin_btn, "hub-tab-active");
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
	enum island_page old_page = app->island_page;
	hide_menu(app);
	app->island_opened_by_hover = false;

	int win_w = gtk_widget_get_width(app->bar_win);
	if (win_w < 640) win_w = 1280;
	double screen_w = (double)(win_w + 20);

	double tw = 340.0, th = 300.0;
	get_island_page_dims(page, &tw, &th);
	if (page == ISLAND_NOTIFY) {
		tw = 500.0;
		th = app->notif_current_has_reply ? 168.0 : 124.0;
	}
	if (page == ISLAND_CALL) {
		bool big = app->call_ringing && !app->call_answering;
		tw = big ? 360.0 : 500.0;
		th = big ? 270.0 : 124.0;
	}
	if (page == ISLAND_CLOCK && app->bar_style != 2) {
		tw = 560.0;
		th = 272.0;
	} else if (page == ISLAND_PILL_PREVIEW) {
		tw = (double)di_pill_preview_width(app);
		th = 54.0;
	} else if (page == ISLAND_SINGLE_HUB) {
		tw = 780.0;
		th = 324.0;
	} else if (page == ISLAND_HOME || page == ISLAND_NETWORK || page == ISLAND_BLUETOOTH) {
		tw = 780.0;
		th = 324.0;
	} else if (is_hub_embedded_page(app, page)) {
		tw = 780.0;
		th = 324.0;
	}
	if (tw > screen_w - 24.0) tw = screen_w - 24.0;
	sync_hub_global_tabs(app, page);

	double acx = (app->bar_style == 1) ? (screen_w * 0.5)
		: (anchor_pill ? get_pill_center_x(app, anchor_pill) : (screen_w * 0.5));
	app->isl_anchor_cx = acx;

	double tx = clamp_d(acx - tw * 0.5, 12.0, screen_w - tw - 12.0);
	double ty = (app->bar_style == 1) ? 8.0 : 6.0;
	if (page == ISLAND_LAUNCHER || page == ISLAND_WALLPAPER) {
		int oh = (app->out_h > 0) ? (app->out_h - 50) : 670;
		tx = clamp_d((screen_w - tw) * 0.5, 12.0, screen_w - tw - 12.0);
		ty = clamp_d(((double)oh - th) * 0.42, 12.0, (double)oh - th - 12.0);
	} else if (page == ISLAND_POWER) {
		tx = clamp_d((screen_w - tw) * 0.5, 12.0, screen_w - tw - 12.0);
		ty = 6.0;
	} else if (page == ISLAND_PILL_PREVIEW) {
		tx = clamp_d((screen_w - tw) * 0.5, 12.0, screen_w - tw - 12.0);
		ty = 4.0;
	} else if (page == ISLAND_SINGLE_HUB || app->bar_style == 1) {
		tx = clamp_d((screen_w - tw) * 0.5, 12.0, screen_w - tw - 12.0);
		ty = 8.0;
	}

	bool was_hidden = (app->island_phase == ANIM_HIDDEN);
	bool from_preview = (app->island_page == ISLAND_PILL_PREVIEW);
	bool page_morph = !was_hidden && !from_preview && old_page != page &&
		island_is_large_panel(old_page) && island_is_large_panel(page);
	tiny_morph_bin_set_content_clip(app->island_card, page_morph);
	app->island_page_clip = page_morph;
	sh70_dbg_child_snaps = 0;
	sh70_dbg_cache_hits = 0;
	if ((was_hidden || from_preview) && page == ISLAND_SINGLE_HUB) {
		app->media_panel_mode = 0;
		/* Media page while a track exists, pixel clock when idle — the
		 * reference's idleView rule. */
		hub_apply_view(app,
			(app->media_available && app->media_track_str[0]) ? 1 : 0);
	}
	hub_media_panel_sync(app);
	if (page == ISLAND_SINGLE_HUB) hub_apply_view(app, app->hub_active_tab);
	app->island_page = page;
	app->island_phase = ANIM_OPENING;
	app->isl_tx = tx;
	app->isl_ty = ty;
	app->isl_tw = tw;
	app->isl_th = th;
	app->isl_cw = tw;
	app->isl_ch = th;
	app->isl_tr = (page == ISLAND_PILL_PREVIEW) ? 20.0 : ((app->bar_style == 1) ? 30.0 : 26.0);

	if (was_hidden) {
		double cw = (app->bar_style == 1)
			? ((app->pill_cur_w > 40.0) ? app->pill_cur_w : (double)di_pill_target_width(app))
			: 144.0;
		double ch = (app->bar_style == 1)
			? ((app->pill_cur_h > 16.0) ? app->pill_cur_h : (double)di_pill_target_height(app))
			: 34.0;
		app->isl_x = clamp_d(acx - cw * 0.5, 12.0, screen_w - cw - 12.0);
		app->isl_y = (app->bar_style == 1) ? (di_pill_is_minimal_compact(app) ? 4.0 : 8.0) : 2.0;
		app->isl_w = cw;
		app->isl_h = ch;
		app->isl_r = (app->bar_style == 1) ? fmin(20.0, ch * 0.5) : 17.0;
		app->isl_alpha = (app->bar_style == 1) ? 1.0 : 0.20;
		app->isl_vx = app->isl_vy = app->isl_vw = app->isl_vh = 0.0;
	}

	gtk_stack_set_transition_duration(GTK_STACK(app->island_stack),
		was_hidden ? 0 : (page_morph ? 260 : 230));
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
		hide_wifi_pw_panel(app);
		set_wifi_status_msg(app, "");
		set_bt_status_msg(app, "");
		refresh_network_bt_page(app, false);
	} else if (page == ISLAND_AUDIO) {
		refresh_audio_page(app);
	} else if (page == ISLAND_MEDIA || page == ISLAND_SINGLE_HUB || page == ISLAND_PILL_PREVIEW) {
		if (page == ISLAND_SINGLE_HUB) {
			poll_ext_telemetry(app);
			fetch_weather_async(app, false);
			if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
			if (app->hub_perf_area) gtk_widget_queue_draw(app->hub_perf_area);
			if (app->hub_weather_area) gtk_widget_queue_draw(app->hub_weather_area);
		} else if (page == ISLAND_PILL_PREVIEW) {
			if (app->pill_preview_area) gtk_widget_queue_draw(app->pill_preview_area);
		}
		start_media_eq_capture(app);
		if (page == ISLAND_SINGLE_HUB || page == ISLAND_PILL_PREVIEW) {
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
		sync_disp_preset_ui(app);
		if (app->home_back_btn) {
			/* Without the old navigation bar the sidebar needs its way back
			 * to the island. */
			gtk_widget_set_visible(app->home_back_btn, app->bar_style == 1);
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

	app->isl_fx = app->isl_x;
	app->isl_fy = app->isl_y;
	app->isl_fw = app->isl_w;
	app->isl_fh = app->isl_h;
	app->isl_fr = app->isl_r;
	app->isl_anim_t0_us = 0;
	app->isl_anim_t = 0.0;
	app->isl_anim_e = 0.0;

	tiny_morph_bin_invalidate_cache(app->island_card,
		was_hidden &&
		page != ISLAND_NETWORK && page != ISLAND_BLUETOOTH &&
		page != ISLAND_SINGLE_HUB);
	sync_island_widgets(app);
	gtk_widget_set_visible(app->island_win, TRUE);
	gtk_window_present(GTK_WINDOW(app->island_win));
	if (app->island_pinned || page == ISLAND_LAUNCHER || page == ISLAND_WALLPAPER) {
		ipc_send(app, "FOCUS_ISLAND\n");
	}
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

static void on_draw_app_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	const char *id = g_object_get_data(G_OBJECT(btn), "win-id");
	if (!id) return;
	char *cmd = g_strdup_printf("FOCUS %s\n", id);
	ipc_send(app, cmd);
	g_free(cmd);
	if (app->draw_open) toggle_draw_pad(app);
}

static void rebuild_running_pills(struct bar_app *app) {
	if (!app->running_box && !app->draw_apps_flow) return;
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
				g_signal_connect(btn, "clicked", G_CALLBACK(on_draw_app_clicked), app);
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
		if (app && app->island_page == ISLAND_NOTIFY && app->shown_notif_id) {
			notifications_dismiss_current(app);
			return TRUE;
		}
		if (app && app->island_page == ISLAND_DEVICE && app->device_event_active) {
			device_event_dismiss_current(app);
			return TRUE;
		}
		if (app && app->island_page == ISLAND_CALL && call_card_visible(app)) {
			call_dismiss_card(app);
			return TRUE;
		}
		hide_island(app);
		return TRUE;
	}
	if (app && app->bar_style == 1 && app->island_pinned &&
			(app->island_phase == ANIM_OPEN || app->island_phase == ANIM_OPENING)) {
		GtkWidget *focus = app->island_win
			? gtk_root_get_focus(GTK_ROOT(app->island_win)) : NULL;
		if (focus && GTK_IS_EDITABLE(focus)) return FALSE;
		if (keyval == GDK_KEY_space || keyval == GDK_KEY_KP_Space) {
			if (focus && GTK_IS_BUTTON(focus)) return FALSE;
			on_media_playpause_clicked(NULL, app);
			return TRUE;
		} else if (keyval == GDK_KEY_Left) {
			on_media_prev_clicked(NULL, app);
			return TRUE;
		} else if (keyval == GDK_KEY_Right) {
			on_media_next_clicked(NULL, app);
			return TRUE;
		}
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

static void set_wifi_pw_msg(struct bar_app *app, const char *msg) {
	if (!app || !app->net_wifi_pw_msg) return;
	if (msg && msg[0]) {
		gtk_label_set_text(GTK_LABEL(app->net_wifi_pw_msg), msg);
		gtk_widget_set_visible(app->net_wifi_pw_msg, TRUE);
	} else {
		gtk_label_set_text(GTK_LABEL(app->net_wifi_pw_msg), "");
		gtk_widget_set_visible(app->net_wifi_pw_msg, FALSE);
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
	set_wifi_pw_msg(app, "");
	if (app->net_wifi_pw_scrim) gtk_widget_set_visible(app->net_wifi_pw_scrim, FALSE);
	if (app->net_wifi_pw_box) gtk_widget_set_visible(app->net_wifi_pw_box, FALSE);
}

static void show_wifi_pw_panel(struct bar_app *app, const char *ssid) {
	if (!app || !app->net_wifi_pw_box || !ssid || !ssid[0]) return;
	snprintf(app->wifi_pending_ssid, sizeof(app->wifi_pending_ssid), "%s", ssid);
	set_wifi_status_msg(app, "");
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
	set_wifi_pw_msg(app, "");
	if (app->net_wifi_pw_scrim) gtk_widget_set_visible(app->net_wifi_pw_scrim, TRUE);
	gtk_widget_set_visible(app->net_wifi_pw_box, TRUE);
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
		char errmsg[220] = {0};
		if (bad_pw && ctx->used_password) {
			snprintf(errmsg, sizeof(errmsg), "%s",
				TR("密码错误或认证失败，请重试", "Wrong password, please retry"));
		} else {
			const char *raw = (err[0]) ? err : out;
			char clean[160] = {0};
			snprintf(clean, sizeof(clean), "%s", raw);
			char *nl = strchr(clean, '\n');
			if (nl) *nl = '\0';
			g_strstrip(clean);
			if (clean[0]) {
				snprintf(errmsg, sizeof(errmsg), "%s: %.120s", TR("连接失败", "Failed"), clean);
			} else {
				snprintf(errmsg, sizeof(errmsg), "%s",
					TR("连接失败，请检查信号或密码", "Connection failed"));
			}
		}
		if (app->net_wifi_pw_box && gtk_widget_get_visible(app->net_wifi_pw_box)) {
			set_wifi_pw_msg(app, errmsg);
			set_wifi_status_msg(app, "");
		} else {
			set_wifi_status_msg(app, errmsg);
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
		const char *msg = TR("密码不能为空", "Password cannot be empty");
		set_wifi_pw_msg(app, msg);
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
	if (!active) hide_wifi_pw_panel(app);
	set_wifi_status_msg(app, active ? TR("正在开启 Wi-Fi…", "Enabling Wi-Fi…")
		: TR("正在关闭 Wi-Fi…", "Disabling Wi-Fi…"));
	const char *const argv[] = {"nmcli", "radio", "wifi", active ? "on" : "off", NULL};
	run_fire_and_forget(argv);
	refresh_network_bt_page(app, active);
}

static void on_bt_switch_toggled(GObject *obj, GParamSpec *pspec, gpointer user_data) {
	(void)pspec;
	struct bar_app *app = user_data;
	if (app->bt_sw_updating) return;
	bool active = gtk_switch_get_active(GTK_SWITCH(obj));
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



/* --------------------------------------------------------------------------
 * Reference-style Wi-Fi / Bluetooth state refresh
 * -------------------------------------------------------------------------- */
static void conn_add_empty(struct bar_app *app, GtkWidget *list,
		const char *icon, const char *title, const char *detail) {
	if (!app || !list) return;
	GtkWidget *empty = conn_make_empty(icon, title, detail);
	gtk_widget_set_vexpand(empty, TRUE);
	gtk_box_append(GTK_BOX(list), empty);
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
	bool eth_up = false;
	char eth_detail[192] = {0};
	char wdev[64] = {0};
	char wradio[32] = {0};
	char wssid[128] = {0};
	char wip[64] = {0};

	if (sections[0]) {
		char **lines = g_strsplit(sections[0], "\n", 16);
		for (int i = 0; lines[i] != NULL; i++) {
			char *line = lines[i];
			if (g_str_has_prefix(line, "ETH=")) {
				char *val = line + 4;
				char *bar = strchr(val, '|');
				if (bar) {
					*bar = '\0';
					const char *dev = val;
					const char *ip = bar + 1;
					if (dev[0]) {
						eth_up = true;
						bool has_ip = (ip && ip[0] && strcmp(ip, "--") != 0);
						snprintf(eth_detail, sizeof(eth_detail), "%s%s%s",
							dev, has_ip ? " · " : "", has_ip ? ip : "");
					}
				}
			} else if (g_str_has_prefix(line, "WDEV=")) {
				g_strlcpy(wdev, line + 5, sizeof(wdev));
			} else if (g_str_has_prefix(line, "WRADIO=")) {
				g_strlcpy(wradio, line + 7, sizeof(wradio));
			} else if (g_str_has_prefix(line, "WNET=")) {
				char *val = line + 5;
				char *bar = strchr(val, '|');
				if (bar) {
					*bar = '\0';
					g_strlcpy(wssid, val, sizeof(wssid));
					g_strlcpy(wip, bar + 1, sizeof(wip));
				}
			}
			g_strstrip(line);
		}
		g_strfreev(lines);
	}

	app->net_wifi_available = (wdev[0] != '\0');
	app->net_wifi_radio_on = (strstr(wradio, "enabled") != NULL);
	bool wifi_connected = (wssid[0] != '\0');

	if (app->net_eth_detail) {
		gtk_label_set_text(GTK_LABEL(app->net_eth_detail), eth_up ? eth_detail : "—");
	}
	if (app->net_eth_section) gtk_widget_set_visible(app->net_eth_section, eth_up);

	char wifi_detail[320];
	if (!app->net_wifi_available) {
		snprintf(wifi_detail, sizeof(wifi_detail), "%s",
			TR("未检测到无线网卡", "No Wi-Fi adapter detected"));
	} else if (!app->net_wifi_radio_on) {
		snprintf(wifi_detail, sizeof(wifi_detail), "%s",
			TR("已关闭 · 打开右侧开关以扫描网络", "Off · turn on the switch to scan"));
	} else if (wifi_connected) {
		bool has_ip = (wip[0] && strcmp(wip, "--") != 0);
		snprintf(wifi_detail, sizeof(wifi_detail), "%s %s%s%s",
			TR("已连接", "Connected to"), wssid, has_ip ? " · " : "",
			has_ip ? wip : "");
	} else {
		snprintf(wifi_detail, sizeof(wifi_detail), "%s",
			TR("已开启，未连接", "On, not connected"));
	}
	if (app->net_wifi_detail_lbl) {
		gtk_label_set_text(GTK_LABEL(app->net_wifi_detail_lbl), wifi_detail);
		gtk_widget_set_tooltip_text(app->net_wifi_detail_lbl, wifi_detail);
	}
	if (app->net_wifi_sw) {
		app->net_sw_updating = true;
		gtk_widget_set_sensitive(app->net_wifi_sw, app->net_wifi_available);
		gtk_switch_set_active(GTK_SWITCH(app->net_wifi_sw),
			app->net_wifi_available && app->net_wifi_radio_on);
		app->net_sw_updating = false;
	}
	if (app->net_wifi_scan_btn) {
		gtk_widget_set_sensitive(app->net_wifi_scan_btn,
			app->net_wifi_available && app->net_wifi_radio_on);
	}

	if (wifi_connected) {
		if (app->wifi_lbl) gtk_label_set_text(GTK_LABEL(app->wifi_lbl), wssid);
		g_strlcpy(app->wifi_ssid_cur, wssid, sizeof(app->wifi_ssid_cur));
	} else {
		app->wifi_ssid_cur[0] = '\0';
		if (app->wifi_lbl) update_network_fallback(app);
	}

	/* --- Wi-Fi network list ------------------------------------------------ */
	if (app->net_wifi_list) {
		clear_box_children(app->net_wifi_list);
		int added = 0;
		if (!app->net_wifi_available) {
			conn_add_empty(app, app->net_wifi_list, "󰤭",
				TR("未检测到无线网卡", "No Wi-Fi adapter"),
				TR("当前设备没有可用的 Wi-Fi 适配器；有线网络仍可正常使用。",
				   "This device has no Wi-Fi adapter. Wired networking still works."));
			if (app->net_wifi_count_lbl) {
				gtk_label_set_text(GTK_LABEL(app->net_wifi_count_lbl),
					TR("可用网络", "Available networks"));
			}
		} else if (!app->net_wifi_radio_on) {
			conn_add_empty(app, app->net_wifi_list, "󰤮",
				TR("Wi-Fi 已关闭", "Wi-Fi is off"),
				TR("打开上方开关即可扫描附近的无线网络。",
				   "Turn the switch on to scan for nearby networks."));
			if (app->net_wifi_count_lbl) {
				gtk_label_set_text(GTK_LABEL(app->net_wifi_count_lbl),
					TR("可用网络", "Available networks"));
			}
		} else if (sections[1]) {
			char **lines = g_strsplit(sections[1], "\n", 36);
			char seen_ssids[12][128];
			for (int i = 0; lines[i] != NULL && added < 12; i++) {
				if (!lines[i][0]) continue;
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
				bool secured = (f[3][0] != '\0' && strcmp(f[3], "--") != 0);
				int sig_v = atoi(f[2][0] ? f[2] : "0");
				const char *sig_ico = (sig_v >= 75) ? "󰤨" :
					(sig_v >= 50 ? "󰤥" : (sig_v >= 25 ? "󰤢" : "󰤟"));

				GtkWidget *row = gtk_button_new();
				gtk_widget_add_css_class(row, "conn-net-row");
				if (in_use) gtk_widget_add_css_class(row, "conn-net-row-active");
				gtk_widget_set_focus_on_click(row, FALSE);
				gtk_widget_set_cursor_from_name(row, "pointer");

				GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
				gtk_widget_set_hexpand(inner, TRUE);
				gtk_widget_set_margin_start(inner, 14);
				gtk_widget_set_margin_end(inner, 14);
				gtk_widget_set_margin_top(inner, 10);
				gtk_widget_set_margin_bottom(inner, 10);

				gtk_box_append(GTK_BOX(inner),
					ref_icon_tile(sig_ico, "conn-net-icon", 34));

				GtkWidget *texts = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
				gtk_widget_set_hexpand(texts, TRUE);
				gtk_widget_set_valign(texts, GTK_ALIGN_CENTER);
				GtkWidget *name_lbl = gtk_label_new(ssid);
				gtk_widget_add_css_class(name_lbl, "conn-net-name");
				gtk_widget_set_halign(name_lbl, GTK_ALIGN_START);
				gtk_label_set_ellipsize(GTK_LABEL(name_lbl), PANGO_ELLIPSIZE_END);
				gtk_box_append(GTK_BOX(texts), name_lbl);

				char meta[220];
				const char *sec_txt = secured ? (f[3][0] ? f[3] : "WPA2")
					: TR("开放网络", "Open network");
				if (in_use) {
					snprintf(meta, sizeof(meta), "%s · %s · %s %d%%",
						TR("已连接", "Connected"), sec_txt, TR("信号", "Signal"), sig_v);
				} else {
					snprintf(meta, sizeof(meta), "%s · %s %d%%", sec_txt,
						TR("信号", "Signal"), sig_v);
				}
				GtkWidget *meta_lbl = gtk_label_new(meta);
				gtk_widget_add_css_class(meta_lbl, "conn-net-meta");
				gtk_widget_set_halign(meta_lbl, GTK_ALIGN_START);
				gtk_label_set_ellipsize(GTK_LABEL(meta_lbl), PANGO_ELLIPSIZE_END);
				gtk_box_append(GTK_BOX(texts), meta_lbl);
				gtk_box_append(GTK_BOX(inner), texts);

				if (in_use) gtk_box_append(GTK_BOX(inner), conn_make_badge(TR("已连接", "Connected")));
				if (secured) {
					GtkWidget *lock = gtk_label_new("󰌾");
					gtk_widget_add_css_class(lock, "conn-net-signal");
					gtk_widget_set_valign(lock, GTK_ALIGN_CENTER);
					gtk_box_append(GTK_BOX(inner), lock);
				}
				gtk_button_set_child(GTK_BUTTON(row), inner);

				g_object_set_data_full(G_OBJECT(row), "ssid", g_strdup(ssid), g_free);
				g_object_set_data(G_OBJECT(row), "wifi-in-use", GINT_TO_POINTER(in_use ? 1 : 0));
				g_object_set_data(G_OBJECT(row), "wifi-sec", GINT_TO_POINTER(secured ? 1 : 0));
				gtk_widget_set_tooltip_text(row,
					in_use ? TR("点击断开此网络", "Click to disconnect") :
					(secured ? TR("点击连接（可能需要密码）", "Click to connect (password may be required)")
					         : TR("点击连接", "Click to connect")));
				g_signal_connect(row, "clicked", G_CALLBACK(on_wifi_ssid_clicked), app);
				gtk_box_append(GTK_BOX(app->net_wifi_list), row);
				added++;
			}
			g_strfreev(lines);
			if (added == 0) {
				conn_add_empty(app, app->net_wifi_list, "󰤯",
					TR("未发现网络", "No networks found"),
					TR("点击右上角扫描按钮重新搜索。", "Tap the scan button to search again."));
			}
			if (app->net_wifi_count_lbl) {
				char cnt[64];
				snprintf(cnt, sizeof(cnt), "%s · %d", TR("可用网络", "Available networks"), added);
				gtk_label_set_text(GTK_LABEL(app->net_wifi_count_lbl), cnt);
			}
		}
	}

	/* --- Bluetooth --------------------------------------------------------- */
	bool bt_available = false;
	bool bt_on = false;
	if (sections[2]) {
		char **lines = g_strsplit(sections[2], "\n", 8);
		for (int i = 0; lines[i] != NULL; i++) {
			if (g_str_has_prefix(lines[i], "BPWR=")) {
				bt_on = (strstr(lines[i] + 5, "yes") != NULL);
			} else if (g_str_has_prefix(lines[i], "BDEV=")) {
				bt_available = (atoi(lines[i] + 5) > 0);
			}
		}
		g_strfreev(lines);
	}
	if (app->bt_sw) {
		app->bt_sw_updating = true;
		gtk_widget_set_sensitive(app->bt_sw, bt_available);
		gtk_switch_set_active(GTK_SWITCH(app->bt_sw), bt_available && bt_on);
		app->bt_sw_updating = false;
	}
	app->bt_dev_cur[0] = '\0';
	app->bt_mac[0] = '\0';
	if (app->bt_list) {
		clear_box_children(app->bt_list);
		if (!bt_available) {
			conn_add_empty(app, app->bt_list, "󰂲",
				TR("未检测到蓝牙控制器", "No Bluetooth controller"),
				TR("当前设备没有可用的蓝牙适配器。", "This device has no Bluetooth adapter."));
		} else if (!bt_on) {
			conn_add_empty(app, app->bt_list, "󰂲",
				TR("蓝牙已关闭", "Bluetooth is off"),
				TR("打开上方开关即可扫描附近的蓝牙设备。",
				   "Turn the switch on to scan for nearby devices."));
		} else if (sections[3]) {
			char **lines = g_strsplit(sections[3], "\n", 32);
			struct bt_row_item {
				char mac[48];
				char name[128];
				bool conn;
				bool paired;
			} items[24];
			int count = 0;
			for (int i = 0; lines[i] != NULL && count < 24; i++) {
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
							g_strlcpy(app->bt_dev_cur, items[count].name,
								sizeof(app->bt_dev_cur));
							g_strlcpy(app->bt_mac, items[count].mac, sizeof(app->bt_mac));
						}
						count++;
					}
				}
				g_strfreev(cols);
			}
			int added = 0;
			for (int pass = 0; pass < 3; pass++) {
				for (int i = 0; i < count; i++) {
					int grp = items[i].conn ? 0 : (items[i].paired ? 1 : 2);
					if (grp != pass) continue;
					GtkWidget *row = gtk_button_new();
					gtk_widget_add_css_class(row, "conn-net-row");
					gtk_widget_set_focus_on_click(row, FALSE);
					gtk_widget_set_cursor_from_name(row, "pointer");
					GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
					gtk_widget_set_hexpand(inner, TRUE);
					gtk_widget_set_margin_start(inner, 14);
					gtk_widget_set_margin_end(inner, 14);
					gtk_widget_set_margin_top(inner, 10);
					gtk_widget_set_margin_bottom(inner, 10);
					gtk_box_append(GTK_BOX(inner),
						ref_icon_tile(items[i].conn ? "󰂱" : "󰂯", "conn-net-icon", 34));
					GtkWidget *texts = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
					gtk_widget_set_hexpand(texts, TRUE);
					gtk_widget_set_valign(texts, GTK_ALIGN_CENTER);
					GtkWidget *name_lbl = gtk_label_new(items[i].name);
					gtk_widget_add_css_class(name_lbl, "conn-net-name");
					gtk_widget_set_halign(name_lbl, GTK_ALIGN_START);
					gtk_label_set_ellipsize(GTK_LABEL(name_lbl), PANGO_ELLIPSIZE_END);
					gtk_box_append(GTK_BOX(texts), name_lbl);
					const char *tag = items[i].conn ? TR("已连接", "Connected")
						: (items[i].paired ? TR("已配对", "Paired") : TR("可配对", "Available"));
					GtkWidget *meta_lbl = gtk_label_new(tag);
					gtk_widget_add_css_class(meta_lbl, "conn-net-meta");
					gtk_widget_set_halign(meta_lbl, GTK_ALIGN_START);
					gtk_box_append(GTK_BOX(texts), meta_lbl);
					gtk_box_append(GTK_BOX(inner), texts);
					if (items[i].conn) {
						gtk_box_append(GTK_BOX(inner),
							conn_make_badge(TR("已连接", "Connected")));
					}
					gtk_button_set_child(GTK_BUTTON(row), inner);
					g_object_set_data_full(G_OBJECT(row), "bt-mac", g_strdup(items[i].mac), g_free);
					g_object_set_data_full(G_OBJECT(row), "bt-name", g_strdup(items[i].name), g_free);
					g_object_set_data(G_OBJECT(row), "bt-conn",
						GINT_TO_POINTER(items[i].conn ? 1 : 0));
					g_object_set_data(G_OBJECT(row), "bt-paired",
						GINT_TO_POINTER(items[i].paired ? 1 : 0));
					gtk_widget_set_tooltip_text(row,
						items[i].conn ? TR("点击断开连接", "Click to disconnect") :
						(items[i].paired ? TR("点击连接", "Click to connect")
						                 : TR("点击配对并连接", "Click to pair and connect")));
					g_signal_connect(row, "clicked", G_CALLBACK(on_bt_dev_clicked), app);
					gtk_box_append(GTK_BOX(app->bt_list), row);
					added++;
				}
			}
			g_strfreev(lines);
			if (added == 0) {
				conn_add_empty(app, app->bt_list, "󰂯",
					TR("附近没有设备", "No devices nearby"),
					TR("点击右上角扫描按钮搜索蓝牙设备。", "Tap the scan button to search for devices."));
			}
		}
	}
	if (app->bt_detail_lbl) {
		char bt_detail[256];
		if (!bt_available) {
			snprintf(bt_detail, sizeof(bt_detail), "%s",
				TR("未检测到蓝牙控制器", "No Bluetooth controller detected"));
		} else if (!bt_on) {
			snprintf(bt_detail, sizeof(bt_detail), "%s", TR("已关闭", "Off"));
		} else if (app->bt_dev_cur[0]) {
			snprintf(bt_detail, sizeof(bt_detail), "%s %s",
				TR("已连接", "Connected to"), app->bt_dev_cur);
		} else {
			snprintf(bt_detail, sizeof(bt_detail), "%s",
				TR("已开启，未连接", "On, not connected"));
		}
		gtk_label_set_text(GTK_LABEL(app->bt_detail_lbl), bt_detail);
	}

	g_strfreev(sections);
	g_free(out);
}

static void refresh_network_bt_page(struct bar_app *app, bool rescan_wifi) {
	if (!app || app->detail_busy) return;
	if (app->net_wifi_count_lbl) {
		gtk_label_set_text(GTK_LABEL(app->net_wifi_count_lbl),
			TR("正在扫描…", "Scanning…"));
	}
	const char *cmd = rescan_wifi
		? "eth=$(LC_ALL=C nmcli -t -f DEVICE,TYPE,STATE dev 2>/dev/null | awk -F: '$2==\"ethernet\"&&$3==\"connected\"{print $1; exit}'); "
		  "eth_ip=$([ -n \"$eth\" ] && ip -4 -o addr show dev \"$eth\" 2>/dev/null | awk '{print $4; exit}' || true); "
		  "wdev=$(LC_ALL=C nmcli -t -f DEVICE,TYPE dev 2>/dev/null | awk -F: '$2==\"wifi\"{print $1; exit}'); "
		  "wip=$([ -n \"$wdev\" ] && ip -4 -o addr show dev \"$wdev\" 2>/dev/null | awk '{print $4; exit}' || true); "
		  "wssid=$(LC_ALL=C nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | sed -n 's/^yes://p' | head -n1); "
		  "printf 'ETH=%s|%s\\n' \"${eth:-}\" \"${eth_ip:---}\"; "
		  "printf 'WDEV=%s\\n' \"${wdev:-}\"; "
		  "printf 'WRADIO=%s\\n' \"$(LC_ALL=C nmcli radio wifi 2>/dev/null || echo disabled)\"; "
		  "printf 'WNET=%s|%s\\n' \"${wssid:-}\" \"${wip:---}\"; "
		  "echo '---SEC---'; "
		  "LC_ALL=C nmcli -t -f IN-USE,SSID,SIGNAL,SECURITY dev wifi list --rescan yes 2>/dev/null | head -n 30; "
		  "echo '---SEC---'; "
		  "printf 'BPWR=%s\\n' \"$(LC_ALL=C bluetoothctl show 2>/dev/null | awk '/Powered:/{print $2; f=1; exit} END{if(!f) print \"no\"}')\"; "
		  "printf 'BDEV=%s\\n' \"$(LC_ALL=C bluetoothctl list 2>/dev/null | grep -c . || true)\"; "
		  "echo '---SEC---'; "
		  "LC_ALL=C bluetoothctl devices 2>/dev/null | while read -r _ mac name; do "
		  "  [ -n \"$mac\" ] || continue; "
		  "  info=$(LC_ALL=C bluetoothctl info \"$mac\" 2>/dev/null); "
		  "  c=$(printf '%s\\n' \"$info\" | grep -q 'Connected: yes' && echo 1 || echo 0); "
		  "  p=$(printf '%s\\n' \"$info\" | grep -q 'Paired: yes' && echo 1 || echo 0); "
		  "  printf '%s|%s|%s|%s\\n' \"$mac\" \"${name:-$mac}\" \"$c\" \"$p\"; "
		  "done"
		: "eth=$(LC_ALL=C nmcli -t -f DEVICE,TYPE,STATE dev 2>/dev/null | awk -F: '$2==\"ethernet\"&&$3==\"connected\"{print $1; exit}'); "
		  "eth_ip=$([ -n \"$eth\" ] && ip -4 -o addr show dev \"$eth\" 2>/dev/null | awk '{print $4; exit}' || true); "
		  "wdev=$(LC_ALL=C nmcli -t -f DEVICE,TYPE dev 2>/dev/null | awk -F: '$2==\"wifi\"{print $1; exit}'); "
		  "wip=$([ -n \"$wdev\" ] && ip -4 -o addr show dev \"$wdev\" 2>/dev/null | awk '{print $4; exit}' || true); "
		  "wssid=$(LC_ALL=C nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | sed -n 's/^yes://p' | head -n1); "
		  "printf 'ETH=%s|%s\\n' \"${eth:-}\" \"${eth_ip:---}\"; "
		  "printf 'WDEV=%s\\n' \"${wdev:-}\"; "
		  "printf 'WRADIO=%s\\n' \"$(LC_ALL=C nmcli radio wifi 2>/dev/null || echo disabled)\"; "
		  "printf 'WNET=%s|%s\\n' \"${wssid:-}\" \"${wip:---}\"; "
		  "echo '---SEC---'; "
		  "LC_ALL=C nmcli -t -f IN-USE,SSID,SIGNAL,SECURITY dev wifi list --rescan no 2>/dev/null | head -n 30; "
		  "echo '---SEC---'; "
		  "printf 'BPWR=%s\\n' \"$(LC_ALL=C bluetoothctl show 2>/dev/null | awk '/Powered:/{print $2; f=1; exit} END{if(!f) print \"no\"}')\"; "
		  "printf 'BDEV=%s\\n' \"$(LC_ALL=C bluetoothctl list 2>/dev/null | grep -c . || true)\"; "
		  "echo '---SEC---'; "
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
		if (app->notch_pill_area && app->bar_style == 1) gtk_widget_queue_draw(app->notch_pill_area);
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


static gboolean on_media_eq_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
	struct bar_app *app = user_data;
	bool is_hub_cb = (app && widget == app->hub_stack);
	if (!app || app->island_phase == ANIM_HIDDEN ||
			(is_hub_cb ? (app->island_page != ISLAND_SINGLE_HUB && app->island_page != ISLAND_PILL_PREVIEW)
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
		if (!app->media_seek_drag) {
			if (app->media_len_sec > 1.0) {
				app->media_pos_sec = fmin(app->media_len_sec, app->media_pos_sec + dt);
			} else {
				app->media_pos_sec = fmod(app->media_pos_sec + dt, 240.0);
			}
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
	app->di_shimmer_phase += dt * 1.45;
	if (app->di_shimmer_phase > 1000.0) app->di_shimmer_phase -= 1000.0;
	app->di_alert_pulse += dt * 4.5;
	if (app->di_alert_pulse > 1000.0) app->di_alert_pulse -= 1000.0;
	/* Smooth BarMeter targets & interpolation */
	app->di_meter_tgt[0] = clamp_d((double)app->cur_vol_pct / 100.0, 0.0, 1.0);
	app->di_meter_tgt[1] = clamp_d((double)app->cur_brt_pct / 100.0, 0.0, 1.0);
	app->di_meter_tgt[2] = clamp_d((double)app->cur_mic_pct / 100.0, 0.0, 1.0);
	for (int mi = 0; mi < 3; mi++) {
		app->di_meter_val[mi] = lerp_d(app->di_meter_val[mi], app->di_meter_tgt[mi], clamp_d(dt * 8.5, 0.0, 1.0));
	}
	/* Advance 5x7 pixel-clock digit vertical roll animations */
	for (int di = 0; di < 6; di++) {
		if (app->di_clk_roll[di] < 1.0) {
			app->di_clk_roll[di] = fmin(1.0, app->di_clk_roll[di] + dt / 0.56);
		}
	}
	if (app->island_page == ISLAND_SINGLE_HUB) {
		if (app->hub_dash_area && app->hub_active_tab == 0) gtk_widget_queue_draw(app->hub_dash_area);
		if (app->hub_media_area && app->hub_active_tab == 1) gtk_widget_queue_draw(app->hub_media_area);
		if (app->hub_time_area && app->hub_active_tab == 2) gtk_widget_queue_draw(app->hub_time_area);
	} else if (app->island_page == ISLAND_PILL_PREVIEW) {
		if (app->pill_preview_area) gtk_widget_queue_draw(app->pill_preview_area);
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
	if (app->clock_tank_area) {
		gtk_widget_queue_draw(app->clock_tank_area);
	}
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
		app->battery_pct = -1;
		app->battery_charging = false;
		if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
		return;
	}
	int cap = -1;
	bool charging = false;
	char bat_name[64] = {0};
	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL) {
		if (strncmp(ent->d_name, "BAT", 3) != 0) continue;
		char path[320];
		snprintf(path, sizeof(path), "/sys/class/power_supply/%s/capacity", ent->d_name);
		FILE *f = fopen(path, "r");
		if (f) {
			if (fscanf(f, "%d", &cap) != 1) cap = -1;
			fclose(f);
			if (cap >= 0) {
				g_strlcpy(bat_name, ent->d_name, sizeof(bat_name));
				break;
			}
		}
	}
	closedir(dir);
	if (cap >= 0 && bat_name[0]) {
		char spath[320];
		snprintf(spath, sizeof(spath), "/sys/class/power_supply/%s/status", bat_name);
		FILE *sf = fopen(spath, "r");
		if (sf) {
			char sbuf[32] = {0};
			if (fgets(sbuf, sizeof(sbuf), sf)) {
				charging = (strncmp(sbuf, "Charging", 8) == 0 ||
					strncmp(sbuf, "Full", 4) == 0);
			}
			fclose(sf);
		}
	}
	if (cap >= 0) {
		char buf[32];
		snprintf(buf, sizeof(buf), "%d%%", cap);
		gtk_label_set_text(GTK_LABEL(app->bat_lbl), buf);
		gtk_widget_set_visible(app->bat_btn, TRUE);
	} else {
		gtk_widget_set_visible(app->bat_btn, FALSE);
	}
	app->battery_pct = cap;
	app->battery_charging = charging;
	if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
}

static void apply_media_art_tex(struct bar_app *app, GdkTexture *tex) {
	g_clear_object(&app->media_art_tex);
	g_clear_pointer(&app->media_art_surf, cairo_surface_destroy);
	app->media_art_surf_w = 0;
	app->media_art_surf_h = 0;
	app->media_art_tex = tex;
	bool has_tex = (tex != NULL);
	if (app->media_cover_bar) {
		gtk_image_set_from_paintable(GTK_IMAGE(app->media_cover_bar),
			has_tex ? GDK_PAINTABLE(tex) : NULL);
		gtk_widget_set_visible(app->media_cover_bar, has_tex);
	}
	if (app->media_img) gtk_widget_set_visible(app->media_img, !has_tex);
	if (app->media_cover_isl) {
		gtk_image_set_from_paintable(GTK_IMAGE(app->media_cover_isl),
			has_tex ? GDK_PAINTABLE(tex) : NULL);
		gtk_widget_set_visible(app->media_cover_isl, has_tex);
	}
	if (app->media_disc_isl) gtk_widget_set_visible(app->media_disc_isl, !has_tex);
	/* Decode the cover off the animation path: the first media-panel open
	 * used to pay for the texture download + ARGB conversion. */
	if (has_tex) (void)media_art_surface_get(app);
}

/* One ARGB surface per track: decode the cover once instead of re-encoding /
 * re-decoding it inside every frame of the media page. */
static cairo_surface_t *media_art_surface_get(struct bar_app *app) {
	if (!app || !app->media_art_tex) return NULL;
	if (app->media_art_surf) return app->media_art_surf;
	GdkTexture *tex = app->media_art_tex;
	int tw = gdk_texture_get_width(tex);
	int th = gdk_texture_get_height(tex);
	if (tw <= 0 || th <= 0) return NULL;
	cairo_surface_t *cs = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, tw, th);
	if (!cs) return NULL;
	gdk_texture_download(tex, cairo_image_surface_get_data(cs),
		(gsize)cairo_image_surface_get_stride(cs));
	cairo_surface_mark_dirty(cs);
	app->media_art_surf = cs;
	app->media_art_surf_w = tw;
	app->media_art_surf_h = th;
	return cs;
}

/* mode: 0 = stretch, 1 = cover-fill crop, 2 = fit/contain. */
static void media_art_paint(cairo_t *cr, struct bar_app *app, double x, double y,
		double w, double h, int mode) {
	cairo_surface_t *surf = media_art_surface_get(app);
	if (!surf || w <= 0.0 || h <= 0.0) return;
	double sw = (double)app->media_art_surf_w;
	double sh = (double)app->media_art_surf_h;
	if (sw <= 0.0 || sh <= 0.0) return;
	double sx = w / sw, sy = h / sh;
	if (mode == 1) {
		double sc = fmax(sx, sy);
		sx = sy = sc;
	} else if (mode == 2) {
		double sc = fmin(sx, sy);
		sx = sy = sc;
	}
	double dw = sw * sx, dh = sh * sy;
	cairo_save(cr);
	cairo_translate(cr, x + (w - dw) * 0.5, y + (h - dh) * 0.5);
	cairo_scale(cr, sx, sy);
	cairo_pattern_t *pat = cairo_pattern_create_for_surface(surf);
	cairo_pattern_set_filter(pat, CAIRO_FILTER_GOOD);
	cairo_set_source(cr, pat);
	cairo_paint(cr);
	cairo_pattern_destroy(pat);
	cairo_restore(cr);
}

static bool youtube_id_from_url(const char *url, char *id, size_t id_sz) {
	if (!url || !url[0] || id_sz < 12) return false;
	const char *p = NULL;
	const char *ybe = strstr(url, "youtu.be/");
	if (ybe) {
		p = ybe + 9;
	} else {
		const char *watch = strstr(url, "youtube.com/watch");
		if (watch) {
			const char *v = strstr(watch, "v=");
			if (v) p = v + 2;
		}
		if (!p) {
			const char *shorts = strstr(url, "youtube.com/shorts/");
			if (shorts) p = shorts + strlen("youtube.com/shorts/");
		}
		if (!p) {
			const char *embed = strstr(url, "youtube.com/embed/");
			if (embed) p = embed + strlen("youtube.com/embed/");
		}
		if (!p) {
			const char *live = strstr(url, "youtube.com/live/");
			if (live) p = live + strlen("youtube.com/live/");
		}
	}
	if (!p) return false;
	for (int i = 0; i < 11; i++) {
		if (!p[i]) return false;
		char c = p[i];
		if (!(g_ascii_isalnum(c) || c == '-' || c == '_')) return false;
		id[i] = c;
	}
	id[11] = '\0';
	return true;
}

static void media_art_cache_path(const char *url, char *out, size_t out_sz) {
	if (!out || out_sz == 0) return;
	out[0] = '\0';
	if (!url || !url[0]) return;
	char *hash = g_compute_checksum_for_string(G_CHECKSUM_SHA1, url, -1);
	char *dir = g_build_filename(g_get_user_cache_dir(), "kasumi", "covers", NULL);
	g_mkdir_with_parents(dir, 0755);
	g_snprintf(out, out_sz, "%s/%s.img", dir, hash);
	g_free(hash);
	g_free(dir);
}

static GdkTexture *media_art_load_cache(const char *url) {
	char path[1024];
	media_art_cache_path(url, path, sizeof(path));
	struct stat st;
	if (!path[0] || stat(path, &st) != 0 || st.st_size <= 1500) return NULL;
	return gdk_texture_new_from_filename(path, NULL);
}

static void media_art_download(struct bar_app *app, const char *url, guint gen);

static void on_media_art_http_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	if (!app) return;
	GBytes *bytes = NULL;
	bool ok = g_subprocess_communicate_finish(G_SUBPROCESS(src), res, &bytes, NULL, NULL);
	gsize sz = (ok && bytes) ? g_bytes_get_size(bytes) : 0;
	if (app->media_art_download_gen != app->media_art_gen) {
		if (bytes) g_bytes_unref(bytes);
		return;
	}
	if (sz > 1500) {
		char path[1024];
		media_art_cache_path(app->media_art_download_url, path, sizeof(path));
		const guint8 *data = g_bytes_get_data(bytes, &sz);
		if (path[0] && data && sz > 0) {
			g_file_set_contents(path, (const gchar *)data, (gssize)sz, NULL);
		}
		GdkTexture *tex = gdk_texture_new_from_bytes(bytes, NULL);
		if (tex) apply_media_art_tex(app, tex);
	} else {
		if (app->media_art_fallback_url[0] &&
				strcmp(app->media_art_fallback_url, app->media_art_download_url) != 0) {
			char fb[1024];
			g_strlcpy(fb, app->media_art_fallback_url, sizeof(fb));
			media_art_download(app, fb, app->media_art_gen);
		} else {
			apply_media_art_tex(app, NULL);
		}
	}
	if (bytes) g_bytes_unref(bytes);
}

static void media_art_download(struct bar_app *app, const char *url, guint gen) {
	if (!url || !url[0] || gen != app->media_art_gen) return;
	g_strlcpy(app->media_art_download_url, url, sizeof(app->media_art_download_url));
	app->media_art_download_gen = gen;
	const char *const argv[] = {
		"curl", "-fsSL", "--max-time", "5", "--max-filesize", "5242880", url, NULL
	};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) return;
	g_subprocess_communicate_async(proc, NULL, NULL, on_media_art_http_done, app);
	g_object_unref(proc);
}

static void update_media_art(struct bar_app *app, const char *art_url,
		const char *track_url) {
	if (!art_url) art_url = "";
	char yt_id[16] = {0};
	char eff[1024];
	char fb[1024] = {0};
	if (youtube_id_from_url(track_url, yt_id, sizeof(yt_id))) {
		g_snprintf(eff, sizeof(eff), "https://i.ytimg.com/vi/%s/maxresdefault.jpg", yt_id);
		g_snprintf(fb, sizeof(fb), "https://i.ytimg.com/vi/%s/hqdefault.jpg", yt_id);
	} else {
		g_strlcpy(eff, art_url, sizeof(eff));
	}
	if (strcmp(app->media_art_url, eff) == 0) return;
	app->media_art_gen++;
	app->media_art_download_gen = 0;
	g_strlcpy(app->media_art_url, eff, sizeof(app->media_art_url));
	g_strlcpy(app->media_art_fallback_url, fb, sizeof(app->media_art_fallback_url));
	app->media_art_download_url[0] = '\0';
	if (!eff[0]) {
		apply_media_art_tex(app, NULL);
		return;
	}
	if (g_str_has_prefix(eff, "file://") || eff[0] == '/') {
		GdkTexture *tex = NULL;
		char *path = g_str_has_prefix(eff, "file://")
			? g_filename_from_uri(eff, NULL, NULL) : g_strdup(eff);
		if (path) {
			tex = gdk_texture_new_from_filename(path, NULL);
			g_free(path);
		}
		apply_media_art_tex(app, tex);
		return;
	}
	if (!(g_str_has_prefix(eff, "http://") || g_str_has_prefix(eff, "https://"))) {
		apply_media_art_tex(app, NULL);
		return;
	}
	GdkTexture *tex = media_art_load_cache(eff);
	if (!tex && fb[0]) tex = media_art_load_cache(fb);
	if (tex) {
		apply_media_art_tex(app, tex);
		return;
	}
	media_art_download(app, eff, app->media_art_gen);
}

/* --- Synced lyrics (port of quickshell-dynamic-island's LRCLIB flow) --- */

struct lyric_line {
	double t;
	char *text;
};

static void lyrics_clear(struct bar_app *app) {
	if (!app) return;
	for (int i = 0; i < app->lyric_count; i++) g_free(app->lyric_lines[i].text);
	g_free(app->lyric_lines);
	app->lyric_lines = NULL;
	app->lyric_count = 0;
	app->lyric_synced = false;
	app->lyric_available = false;
}

static int lyric_cmp(const void *a, const void *b) {
	const struct lyric_line *la = a;
	const struct lyric_line *lb = b;
	if (la->t < lb->t) return -1;
	if (la->t > lb->t) return 1;
	return 0;
}

static int lyric_parse_timestamp(const char *s, double *out) {
	if (!s || s[0] != '[') return 0;
	const char *p = s + 1;
	int mm = 0, digits = 0;
	while (*p >= '0' && *p <= '9' && digits < 4) {
		mm = mm * 10 + (*p - '0');
		p++;
		digits++;
	}
	if (digits == 0 || *p != ':') return 0;
	p++;
	int ss = 0;
	digits = 0;
	while (*p >= '0' && *p <= '9' && digits < 2) {
		ss = ss * 10 + (*p - '0');
		p++;
		digits++;
	}
	if (digits == 0) return 0;
	double frac = 0.0;
	if (*p == '.' || *p == ':') {
		p++;
		int fd = 0, fv = 0;
		while (*p >= '0' && *p <= '9' && fd < 3) {
			fv = fv * 10 + (*p - '0');
			p++;
			fd++;
		}
		if (fd == 1) frac = fv / 10.0;
		else if (fd == 2) frac = fv / 100.0;
		else if (fd == 3) frac = fv / 1000.0;
	}
	if (*p != ']') return 0;
	*out = mm * 60.0 + ss + frac;
	return (int)(p - s) + 1;
}

static char *lyric_clip_text(const char *s) {
	if (!s) return g_strdup("");
	while (*s == ' ' || *s == '\t') s++;
	char *t = g_strdup(s);
	gsize len = strlen(t);
	while (len > 0) {
		char c = t[len - 1];
		if (c == '\r' || c == '\n' || c == ' ' || c == '\t') t[--len] = '\0';
		else break;
	}
	if (len > 200) {
		len = 200;
		while (len > 0 && (((unsigned char)t[len]) & 0xC0) == 0x80) len--;
		t[len] = '\0';
	}
	return t;
}

static void lyrics_add_line(struct bar_app *app, double t, const char *text) {
	if (app->lyric_count >= 5000) return;
	app->lyric_lines = g_renew(struct lyric_line, app->lyric_lines,
		(gsize)app->lyric_count + 1);
	app->lyric_lines[app->lyric_count].t = t;
	app->lyric_lines[app->lyric_count].text = lyric_clip_text(text ? text : "");
	app->lyric_count++;
}

static void lyrics_parse(struct bar_app *app, const char *raw) {
	lyrics_clear(app);
	if (!raw || !raw[0]) return;
	gchar **lines = g_strsplit(raw, "\n", 5001);
	bool synced = false;
	for (int li = 0; lines[li]; li++) {
		const char *line = lines[li];
		const char *p = line;
		double stamps[16];
		int ns = 0;
		while (*p == '[') {
			double ts = 0.0;
			int used = lyric_parse_timestamp(p, &ts);
			if (used <= 0) break;
			if (ns < 16) stamps[ns++] = ts;
			p += used;
		}
		/* Skip LRC metadata tags such as [ar:Artist] / [ti:Title]. */
		if (ns == 0 && line[0] == '[') {
			const char *close = strchr(line, ']');
			if (close && !(line[1] >= '0' && line[1] <= '9')) continue;
		}
		char *text = lyric_clip_text(p);
		if (text[0] || ns > 0) {
			if (ns > 0) {
				synced = true;
				for (int k = 0; k < ns; k++) lyrics_add_line(app, stamps[k], text);
			} else {
				lyrics_add_line(app, -1.0, text);
			}
		}
		g_free(text);
	}
	g_strfreev(lines);
	app->lyric_synced = synced;
	if (synced && app->lyric_count > 1) {
		qsort(app->lyric_lines, (size_t)app->lyric_count,
			sizeof(struct lyric_line), lyric_cmp);
	}
	app->lyric_available = (app->lyric_count > 0);
}

static char *lyric_json_string(const char *json, const char *key) {
	if (!json || !key) return NULL;
	char pat[64];
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	const char *p = strstr(json, pat);
	if (!p) return NULL;
	p += strlen(pat);
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
	if (*p != ':') return NULL;
	p++;
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
	if (*p != '"') return NULL;
	p++;
	GString *out = g_string_new(NULL);
	while (*p) {
		if (*p == '"') break;
		if (*p == '\\' && p[1]) {
			p++;
			switch (*p) {
			case 'n': g_string_append_c(out, '\n'); p++; break;
			case 't': g_string_append_c(out, '\t'); p++; break;
			case 'r': g_string_append_c(out, '\r'); p++; break;
			case 'b': g_string_append_c(out, '\b'); p++; break;
			case 'f': g_string_append_c(out, '\f'); p++; break;
			case '"': g_string_append_c(out, '"'); p++; break;
			case '\\': g_string_append_c(out, '\\'); p++; break;
			case '/': g_string_append_c(out, '/'); p++; break;
			case 'u': {
				unsigned int cp = 0;
				bool hex_ok = true;
				for (int i = 0; i < 4; i++) {
					const char *h = p + 1 + i;
					unsigned int v;
					if (*h >= '0' && *h <= '9') v = (unsigned)(*h - '0');
					else if (*h >= 'a' && *h <= 'f') v = (unsigned)(*h - 'a' + 10);
					else if (*h >= 'A' && *h <= 'F') v = (unsigned)(*h - 'A' + 10);
					else { hex_ok = false; break; }
					cp = (cp << 4) | v;
				}
				p += 5;
				gunichar uc = hex_ok ? (gunichar)cp : (gunichar)0xFFFD;
				if (hex_ok && cp >= 0xD800 && cp <= 0xDBFF &&
						p[0] == '\\' && p[1] == 'u') {
					unsigned int lo = 0;
					bool lok = true;
					for (int i = 0; i < 4; i++) {
						const char *h = p + 2 + i;
						unsigned int v;
						if (*h >= '0' && *h <= '9') v = (unsigned)(*h - '0');
						else if (*h >= 'a' && *h <= 'f') v = (unsigned)(*h - 'a' + 10);
						else if (*h >= 'A' && *h <= 'F') v = (unsigned)(*h - 'A' + 10);
						else { lok = false; break; }
						lo = (lo << 4) | v;
					}
					if (lok && lo >= 0xDC00 && lo <= 0xDFFF) {
						uc = (gunichar)(0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00));
						p += 6;
					}
				}
				char ubuf[8];
				int n = g_unichar_to_utf8(uc, ubuf);
				if (n > 0) g_string_append_len(out, ubuf, n);
				break;
			}
			default:
				g_string_append_c(out, *p);
				p++;
				break;
			}
		} else {
			g_string_append_c(out, *p);
			p++;
		}
	}
	return g_string_free(out, FALSE);
}

static void lyrics_start_fetch(struct bar_app *app);
static void lyrics_request(struct bar_app *app);
static void on_lyrics_fetch_done(GObject *src, GAsyncResult *res, gpointer user_data);

static gboolean on_lyrics_fetch_timeout(gpointer data) {
	struct bar_app *app = data;
	app->lyric_timeout_id = 0;
	if (app->lyric_proc) g_subprocess_force_exit(app->lyric_proc);
	return G_SOURCE_REMOVE;
}

static void on_lyrics_fetch_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	GSubprocess *proc = G_SUBPROCESS(src);
	app->lyric_curl_busy = false;
	if (app->lyric_timeout_id) {
		g_source_remove(app->lyric_timeout_id);
		app->lyric_timeout_id = 0;
	}
	char *out = NULL;
	gboolean ok = g_subprocess_communicate_utf8_finish(proc, res, &out, NULL, NULL);
	gsize out_len = (out && ok) ? strlen(out) : 0;
	app->lyric_proc = NULL;
	g_object_unref(proc);
	bool current = (strcmp(app->lyric_fetch_key, app->lyric_key) == 0) &&
		app->media_lyrics_enabled;
	if (current && ok && out && out_len > 0 && out_len <= 5 * 1024 * 1024) {
		const char *p = out;
		while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
		char *synced = NULL;
		char *plain = NULL;
		const char *raw = NULL;
		if (*p == '{') {
			synced = lyric_json_string(out, "syncedLyrics");
			plain = lyric_json_string(out, "plainLyrics");
			raw = (synced && synced[0]) ? synced : plain;
		} else if (*p != '\0') {
			raw = p;
		}
		if (raw && raw[0]) {
			if (app->lyric_cache_path[0]) {
				g_file_set_contents(app->lyric_cache_path, raw, -1, NULL);
			}
			lyrics_parse(app, raw);
		} else {
			lyrics_clear(app);
		}
		g_free(synced);
		g_free(plain);
		app->lyric_loading = false;
	} else if (current) {
		lyrics_clear(app);
		app->lyric_loading = false;
	}
	g_free(out);
	if (app->lyric_retry_pending) {
		app->lyric_retry_pending = false;
		if (app->lyric_loading && app->media_lyrics_enabled && app->lyric_key[0]) {
			lyrics_start_fetch(app);
		}
	} else if (!current && app->lyric_loading && app->media_lyrics_enabled &&
			app->lyric_key[0]) {
		lyrics_start_fetch(app);
	}
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void lyrics_start_fetch(struct bar_app *app) {
	if (!app->media_lyrics_enabled) return;
	if (app->lyric_curl_busy) {
		app->lyric_retry_pending = true;
		return;
	}
	if (!app->lyric_key[0]) return;
	const char *artist = app->media_artist_str;
	const char *title = app->media_track_str;
	if (!title[0]) return;

	/* Multi-source fetcher: NetEase Cloud Music Web API first (handles NetEase Web
	 * MPRIS titles, CJK/JP songs, missing artist, "- 网易云音乐" suffixes),
	 * then falls back to lrclib.net /api/get and /api/search. */
	static const char *py_script =
		"import sys, re, json, urllib.request, urllib.parse\n"
		"raw_t = (sys.argv[1] if len(sys.argv) > 1 else '').strip()\n"
		"raw_a = (sys.argv[2] if len(sys.argv) > 2 else '').strip()\n"
		"dur = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3].isdigit() else 0\n"
		"for suf in [' - 网易云音乐', ' - 单曲 - 网易云音乐', ' - QQ音乐', ' - 酷狗音乐', ' - YouTube', ' - bilibili', ' _ 网易云音乐']:\n"
		"    if raw_t.endswith(suf): raw_t = raw_t[:-len(suf)].strip()\n"
		"if not raw_a and ' - ' in raw_t:\n"
		"    parts = raw_t.split(' - ', 1)\n"
		"    raw_t, raw_a = parts[0].strip(), parts[1].strip()\n"
		"clean_t = re.sub(r'\\s*[\\(（\\[【][^\\)）\\]】]*(live|ver|mix|remix|cover|翻自|伴奏|纯音乐|official|mv|pv)[^\\)）\\]】]*[\\)）\\]】]', '', raw_t, flags=re.I).strip() or raw_t\n"
		"clean_a = re.split(r'[/,、&]', raw_a)[0].strip() if raw_a else ''\n"
		"hdrs = {'User-Agent': 'Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36', 'Referer': 'https://music.163.com/'}\n"
		"def get_json(url, timeout=5):\n"
		"    req = urllib.request.Request(url, headers=hdrs)\n"
		"    with urllib.request.urlopen(req, timeout=timeout) as r:\n"
		"        return json.loads(r.read().decode('utf-8', 'ignore'))\n"
		"def try_netease(q):\n"
		"    try:\n"
		"        u = 'https://music.163.com/api/search/get/web?type=1&limit=5&offset=0&s=' + urllib.parse.quote(q)\n"
		"        d = get_json(u)\n"
		"        songs = (d.get('result') or {}).get('songs') or []\n"
		"        for s in songs[:3]:\n"
		"            sid = s.get('id')\n"
		"            if not sid: continue\n"
		"            ld = get_json(f'https://music.163.com/api/song/lyric?id={sid}&lv=1&kv=1&tv=-1')\n"
		"            lrc = ((ld.get('lrc') or {}).get('lyric') or '').strip()\n"
		"            if lrc and len(lrc) > 12:\n"
		"                return lrc\n"
		"    except Exception:\n"
		"        pass\n"
		"    return ''\n"
		"out = ''\n"
		"queries = []\n"
		"if clean_a: queries.append(f'{clean_t} {clean_a}')\n"
		"queries.append(clean_t)\n"
		"for q in queries:\n"
		"    out = try_netease(q)\n"
		"    if out: break\n"
		"if not out:\n"
		"    try:\n"
		"        params = {'track_name': clean_t}\n"
		"        if clean_a: params['artist_name'] = clean_a\n"
		"        if dur > 0: params['duration'] = str(dur)\n"
		"        d = get_json('https://lrclib.net/api/get?' + urllib.parse.urlencode(params))\n"
		"        out = (d.get('syncedLyrics') or d.get('plainLyrics') or '').strip()\n"
		"    except Exception:\n"
		"        pass\n"
		"if not out:\n"
		"    try:\n"
		"        q = f'{clean_t} {clean_a}'.strip()\n"
		"        arr = get_json('https://lrclib.net/api/search?q=' + urllib.parse.quote(q))\n"
		"        if isinstance(arr, list):\n"
		"            for item in arr[:5]:\n"
		"                out = (item.get('syncedLyrics') or item.get('plainLyrics') or '').strip()\n"
		"                if out: break\n"
		"    except Exception:\n"
		"        pass\n"
		"if out:\n"
		"    sys.stdout.write(out)\n";

	char dur_s[16];
	snprintf(dur_s, sizeof(dur_s), "%d", (app->media_len_sec > 0.5) ? (int)lround(app->media_len_sec) : 0);
	const char *const argv[] = {"python3", "-c", py_script, title, artist, dur_s, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) {
		app->lyric_loading = false;
		return;
	}
	g_strlcpy(app->lyric_fetch_key, app->lyric_key, sizeof(app->lyric_fetch_key));
	app->lyric_curl_busy = true;
	app->lyric_proc = proc;
	app->lyric_timeout_id = g_timeout_add_seconds(14, on_lyrics_fetch_timeout, app);
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_lyrics_fetch_done, app);
}

static void lyrics_sync_button(struct bar_app *app) {
	if (!app || !app->hub_lyrics_btn) return;
	ref_chip_set_active(app->hub_lyrics_btn,
		app->show_lyrics && app->hub_active_tab == 1);
}

static void on_hub_lyrics_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (!app->media_lyrics_enabled) return;
	if (app->hub_active_tab != 1) hub_apply_view(app, 1);
	if (app->media_panel_mode != 0) {
		app->media_panel_mode = 0;
		hub_media_panel_sync(app);
	}
	app->show_lyrics = !app->show_lyrics;
	if (app->show_lyrics) lyrics_request(app);
	hub_apply_view(app, 1);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void lyrics_request(struct bar_app *app) {
	if (!app) return;
	const char *artist = app->media_artist_str;
	const char *title = app->media_track_str;
	if (!app->media_available || !title[0]) {
		if (app->lyric_key[0]) {
			app->lyric_key[0] = '\0';
			lyrics_clear(app);
			app->lyric_loading = false;
			if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		}
		return;
	}
	char key[512];
	snprintf(key, sizeof(key), "%s\t%s", artist, title);
	if (strcmp(key, app->lyric_key) == 0) return;
	g_strlcpy(app->lyric_key, key, sizeof(app->lyric_key));
	lyrics_clear(app);
	app->lyric_loading = app->media_lyrics_enabled;
	if (!app->media_lyrics_enabled) {
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		return;
	}
	char *low_a = g_utf8_strdown(artist, -1);
	char *low_t = g_utf8_strdown(title, -1);
	char *hkey = g_strdup_printf("%s\n%s", low_a, low_t);
	char *hash = g_compute_checksum_for_string(G_CHECKSUM_SHA1, hkey, -1);
	char *dir = g_build_filename(g_get_user_cache_dir(), "kasumi", "lyrics", NULL);
	g_mkdir_with_parents(dir, 0755);
	char *path = g_strdup_printf("%s/%s.lrc", dir, hash);
	g_strlcpy(app->lyric_cache_path, path, sizeof(app->lyric_cache_path));
	g_free(low_a);
	g_free(low_t);
	g_free(hkey);
	g_free(hash);
	g_free(dir);
	g_free(path);
	char *data = NULL;
	gsize len = 0;
	if (g_file_get_contents(app->lyric_cache_path, &data, &len, NULL)) {
		if (len > 0) {
			lyrics_parse(app, data);
			app->lyric_loading = false;
			g_free(data);
			if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
			return;
		}
		g_free(data);
		struct stat st;
		if (stat(app->lyric_cache_path, &st) == 0 &&
				(time(NULL) - st.st_mtime) < 604800) {
			app->lyric_loading = false;
			if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
			return;
		}
	}
	lyrics_start_fetch(app);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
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
	gsize nlines = lines ? g_strv_length(lines) : 0;
	if (nlines > 0 && lines[0] && strncmp(lines[0], "Volume:", 7) == 0) {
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

	if (nlines > 1 && lines[0] && lines[1]) {
		char *sep = strchr(lines[1], '|');
		if (sep) {
			*sep = '\0';
			g_strstrip(lines[1]);
			const char *st = lines[1];
			char **meta = g_strsplit(sep + 1, "|||", 7);
			gsize meta_n = meta ? g_strv_length(meta) : 0;
			for (gsize mi = 0; mi < meta_n; mi++) {
				g_strstrip(meta[mi]);
			}
			const char *title = (meta_n > 0 && meta[0][0]) ? meta[0] : "";
			const char *artist = (meta_n > 1 && meta[1][0]) ? meta[1] : "";
			const char *art_url = (meta_n > 2 && meta[2][0]) ? meta[2] : "";
			const char *track_url = (meta_n > 5 && meta[5][0]) ? meta[5] : "";
			const char *pname = (meta_n > 6 && meta[6][0]) ? meta[6] : "";
			if (pname[0]) {
				g_strlcpy(app->media_player_name, pname, sizeof(app->media_player_name));
				g_strstrip(app->media_player_name);
			} else {
				app->media_player_name[0] = '\0';
			}
			bool in_grace = (g_get_monotonic_time() < app->media_act_grace_us);
			bool polled_playing = (strcmp(st, "Playing") == 0);
			app->media_available = (title[0] != '\0');
			double len_s = 0.0;
			if (meta_n > 3 && meta[3] && meta[3][0]) {
				double len_us = g_ascii_strtod(meta[3], NULL);
				if (len_us > 0.0) len_s = len_us / 1000000.0;
			}
			app->media_len_sec = (len_s > 0.5) ? len_s : 0.0;
			double pos_s = 0.0;
			if (meta_n > 4 && meta[4] && meta[4][0]) {
				pos_s = g_ascii_strtod(meta[4], NULL);
				if (pos_s >= 1000000.0) pos_s /= 1000000.0;
			}
			if (pos_s < 0.0) pos_s = 0.0;
			if (app->media_len_sec > 1.0 && pos_s > app->media_len_sec) pos_s = app->media_len_sec;
			if (!in_grace) app->media_pos_sec = pos_s;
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
			update_media_art(app, art_url, track_url);
			lyrics_request(app);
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

	if (nlines > 2 && lines[0] && lines[1] && lines[2]) {
		g_strstrip(lines[2]);
		if (lines[2][0]) {
			gtk_label_set_text(GTK_LABEL(app->wifi_lbl), lines[2]);
			g_strlcpy(app->wifi_ssid_cur, lines[2], sizeof(app->wifi_ssid_cur));
		} else {
			app->wifi_ssid_cur[0] = '\0';
			update_network_fallback(app);
		}
	}

	if (nlines > 3 && lines[3]) {
		char *sp = strchr(lines[3], '|');
		if (sp) {
			*sp = '\0';
			g_strstrip(lines[3]);
			g_strstrip(sp + 1);
			g_strlcpy(app->media_shuffle, lines[3][0] ? lines[3] : "Off",
				sizeof(app->media_shuffle));
			g_strlcpy(app->media_loop, (sp + 1)[0] ? sp + 1 : "None",
				sizeof(app->media_loop));
			media_modes_sync_buttons(app);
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
		"  tt=$(playerctl -p \"$p\" metadata --format '{{title}}|||{{artist}}|||{{mpris:artUrl}}|||{{mpris:length}}|||{{position}}|||{{xesam:url}}' 2>/dev/null | tr -d '\\r\\n' || true); "
		"  printf '%s|%s|||%s\\n' \"$st\" \"$tt\" \"$p\"; "
		"else printf '|\\n'; fi; "
		"w=$(LC_ALL=C nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | sed -n 's/^yes://p' | head -n1); printf '%s\\n' \"$w\"; "
		"if [ -n \"$p\" ]; then "
		"  sh=$(timeout 1 playerctl -p \"$p\" shuffle 2>/dev/null | tr -d '\\r\\n'); "
		"  lo=$(timeout 1 playerctl -p \"$p\" loop 2>/dev/null | tr -d '\\r\\n'); "
		"  printf '%s|%s\\n' \"$sh\" \"$lo\"; "
		"else printf '|\\n'; fi";
	const char *const argv[] = {"/bin/sh", "-c", cmd, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) return;
	app->async_busy = true;
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_async_status_done, app);
	g_object_unref(proc);
}

static void on_privacy_activity_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	app->privacy_busy = false;
	char *out = NULL;
	if (!g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &out, NULL, NULL) ||
			!out) {
		g_free(out);
		return;
	}
	int m = 0, c = 0;
	char callapp[128] = {0};
	sscanf(out, "%d %d %127s", &m, &c, callapp);
	g_free(out);
	bool new_mic = (m != 0);
	bool new_cam = (c != 0);
	if (app->mic_active != new_mic) {
		app->mic_active = new_mic;
		device_event_push(app, 1, new_mic);
		if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
	}
	if (app->camera_active != new_cam) {
		app->camera_active = new_cam;
		device_event_push(app, 2, new_cam);
		if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
	}
	call_update_pipewire(app, callapp);
}

/* Mirrors quickshell-dynamic-island's privacy detection: the default PipeWire
 * source reporting State: running means something is capturing, and fuser on
 * /dev/video* means something is using the camera. */
static void poll_privacy_activity(struct bar_app *app) {
	if (app->privacy_busy) return;
	const char *cmd =
		"m=0; c=0; "
		"if command -v pactl >/dev/null 2>&1; then "
		"  src=$(timeout 1 pactl get-default-source 2>/dev/null | tr -d '\\r\\n'); "
		"  st=$(timeout 1 pactl list sources 2>/dev/null | awk -v t=\"$src\" "
		"    '$1==\"Name:\"{hit=($2==t)} hit && $1==\"State:\"{print tolower($2); exit}'); "
		"  [ \"$st\" = \"running\" ] && m=1; "
		"fi; "
		"if command -v fuser >/dev/null 2>&1 && fuser /dev/video* >/dev/null 2>&1; then c=1; fi; "
		"app=\"\"; "
		"if command -v pactl >/dev/null 2>&1; then "
		"  sink=$(pactl list sink-inputs 2>/dev/null | sed -n 's/.*application\\.name = \"\\(.*\\)\"/\\1/p;s/.*application\\.process\\.binary = \"\\(.*\\)\"/\\1/p' | tr '[:upper:]' '[:lower:]'); "
		"  cap=$(pactl list source-outputs 2>/dev/null | sed -n 's/.*application\\.name = \"\\(.*\\)\"/\\1/p;s/.*application\\.process\\.binary = \"\\(.*\\)\"/\\1/p' | tr '[:upper:]' '[:lower:]'); "
		"  for a in $sink; do case \"$a\" in *signal*|*telegram*|*whatsapp*) for b in $cap; do [ \"$b\" = \"$a\" ] && { app=\"$a\"; break 2; }; done;; esac; done; "
		"fi; "
		"printf '%s %s %s\\n' \"$m\" \"$c\" \"$app\"";
	const char *const argv[] = {"/bin/sh", "-c", cmd, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) return;
	app->privacy_busy = true;
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_privacy_activity_done, app);
	g_object_unref(proc);
}

/* --- Notifications: org.freedesktop.Notifications server --- */

struct kasumi_notif {
	guint32 id;
	char *app_name;
	char *icon;
	char *summary;
	char *body;
	char **action_ids;
	char **action_labels;
	int n_actions;
	bool has_reply;
	char *reply_placeholder;
	char *reply_submit_label;
	gint64 expire_us;
};

static void notif_free(gpointer data) {
	struct kasumi_notif *n = data;
	if (!n) return;
	g_free(n->app_name);
	g_free(n->icon);
	g_free(n->summary);
	g_free(n->body);
	for (int i = 0; i < n->n_actions; i++) {
		g_free(n->action_ids[i]);
		g_free(n->action_labels[i]);
	}
	g_free(n->action_ids);
	g_free(n->action_labels);
	g_free(n->reply_placeholder);
	g_free(n->reply_submit_label);
	g_free(n);
}

static struct kasumi_notif *notif_find(struct bar_app *app, guint32 id) {
	if (!app || !app->notifications || id == 0) return NULL;
	for (guint i = 0; i < app->notifications->len; i++) {
		struct kasumi_notif *n = g_ptr_array_index(app->notifications, i);
		if (n && n->id == id) return n;
	}
	return NULL;
}

static struct kasumi_notif *notif_newest(struct bar_app *app) {
	if (!app || !app->notifications || app->notifications->len == 0) return NULL;
	return g_ptr_array_index(app->notifications, app->notifications->len - 1);
}

static void notif_emit_signal(struct bar_app *app, const char *signal_name, GVariant *params) {
	if (!app || !app->notif_conn || !app->notif_name_owned) return;
	g_dbus_connection_emit_signal(app->notif_conn, NULL,
		"/org/freedesktop/Notifications", "org.freedesktop.Notifications",
		signal_name, params, NULL);
}

static void notif_ui_rebuild(struct bar_app *app);
static void notif_show_newest(struct bar_app *app);
static void notif_finish(struct bar_app *app);
static void notif_dismiss(struct bar_app *app, guint32 id, guint32 reason);

static void on_notif_action_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	guint32 id = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "notif-id"));
	const char *action = g_object_get_data(G_OBJECT(btn), "notif-action");
	if (!action || id == 0) return;
	notif_emit_signal(app, "ActionInvoked", g_variant_new("(us)", id, action));
	notif_dismiss(app, id, 2);
}

static void on_notif_copy_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	guint32 id = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "notif-id"));
	struct kasumi_notif *n = notif_find(app, id);
	if (!n) return;
	GdkClipboard *cb = gdk_display_get_clipboard(gdk_display_get_default());
	if (cb) gdk_clipboard_set_text(cb, n->body);
}

static void on_notif_close_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	guint32 id = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "notif-id"));
	if (id == 0) id = app->shown_notif_id;
	if (id != 0) notif_dismiss(app, id, 2);
}

static void on_notif_reply_send(GtkWidget *w, gpointer user_data) {
	(void)w;
	struct bar_app *app = user_data;
	if (!app->shown_notif_id || !app->notify_reply_entry) return;
	const char *raw = gtk_editable_get_text(GTK_EDITABLE(app->notify_reply_entry));
	char *text = g_strstrip(g_strdup(raw ? raw : ""));
	if (!text[0]) {
		g_free(text);
		return;
	}
	guint32 id = app->shown_notif_id;
	notif_emit_signal(app, "NotificationReplied", g_variant_new("(us)", id, text));
	g_free(text);
	notif_dismiss(app, id, 2);
}

/* The notification record keeps an absolute expiry but not the original
 * timeout, so the progress line uses the first remaining value seen for the
 * shown notification as its full scale (the bar then empties in step with the
 * countdown). Kept as file-scope state so no struct layout changes are needed. */
static guint32 ref_notif_prog_id;
static gint64 ref_notif_prog_total_us;
static double ref_notif_prog_ratio;

static void notif_ui_update_countdown(struct bar_app *app) {
	if (!app || !app->notify_time_lbl) return;
	struct kasumi_notif *n = notif_find(app, app->shown_notif_id);
	bool has_expiry = (n && n->expire_us > 0);
	gint64 rem_us = 0;
	char buf[16] = "";
	if (has_expiry) {
		rem_us = n->expire_us - g_get_monotonic_time();
		int secs = (int)((rem_us + 999999) / 1000000);
		if (secs < 0) secs = 0;
		snprintf(buf, sizeof(buf), "%ds", secs);
	}
	gtk_label_set_text(GTK_LABEL(app->notify_time_lbl), buf);
	if (has_expiry) {
		if (ref_notif_prog_id != app->shown_notif_id || ref_notif_prog_total_us <= 0) {
			ref_notif_prog_id = app->shown_notif_id;
			ref_notif_prog_total_us = rem_us > 0 ? rem_us : 1;
		}
		ref_notif_prog_ratio = clamp_d((double)rem_us / (double)ref_notif_prog_total_us,
			0.0, 1.0);
	} else {
		ref_notif_prog_id = app->shown_notif_id;
		ref_notif_prog_total_us = 0;
		ref_notif_prog_ratio = 0.0;
	}
	if (app->notify_page) {
		GtkWidget *prog = g_object_get_data(G_OBJECT(app->notify_page),
			"ref-notify-progress");
		if (prog) gtk_widget_queue_draw(prog);
	}
}

static GIcon *notif_icon_for(const char *icon) {
	if (!icon || !icon[0]) return NULL;
	if (g_str_has_prefix(icon, "file://")) {
		GFile *f = g_file_new_for_uri(icon);
		GIcon *gi = g_file_icon_new(f);
		g_object_unref(f);
		return gi;
	}
	if (icon[0] == '/') {
		GFile *f = g_file_new_for_path(icon);
		GIcon *gi = g_file_icon_new(f);
		g_object_unref(f);
		return gi;
	}
	return g_themed_icon_new(icon);
}

/* Whether the notification supplies a usable icon; used to pick between the
 * real (coloured) app icon and the cairo-drawn music-note placeholder. */
static bool notif_icon_resolvable(const char *icon) {
	if (!icon || !icon[0]) return false;
	if (g_str_has_prefix(icon, "file://")) {
		GFile *f = g_file_new_for_uri(icon);
		bool ok = f && g_file_query_exists(f, NULL);
		if (f) g_object_unref(f);
		return ok;
	}
	if (icon[0] == '/') return g_file_test(icon, G_FILE_TEST_EXISTS);
	GdkDisplay *dpy = gdk_display_get_default();
	GtkIconTheme *theme = dpy ? gtk_icon_theme_get_for_display(dpy) : NULL;
	return theme && gtk_icon_theme_has_icon(theme, icon);
}

/* Keep app-supplied action labels from stretching the chip row past the
 * fixed 500px card width; long labels ellipsize inside a capped chip. */
static void ref_notif_cap_button_label(GtkWidget *btn, int max_chars) {
	if (!btn || !GTK_IS_BUTTON(btn)) return;
	GtkWidget *lbl = gtk_button_get_child(GTK_BUTTON(btn));
	if (lbl && GTK_IS_LABEL(lbl)) {
		gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
		gtk_label_set_max_width_chars(GTK_LABEL(lbl), max_chars);
	}
}

static void notif_ui_rebuild(struct bar_app *app) {
	struct kasumi_notif *n = notif_find(app, app->shown_notif_id);
	if (!app->notify_page || !n) return;
	app->notif_current_has_reply = n->has_reply;
	if (app->notify_app_lbl) {
		const char *raw = n->app_name[0] ? n->app_name : TR("通知", "Notification");
		char *upper = g_utf8_strup(raw, -1);
		gtk_label_set_text(GTK_LABEL(app->notify_app_lbl), upper ? upper : raw);
		g_free(upper);
	}
	/* A notification without a summary keeps its body as the primary line so
	 * the card never shows an empty headline with the text duplicated below. */
	bool has_summary = n->summary[0] != '\0';
	bool has_body = n->body[0] != '\0';
	const char *headline = has_summary ? n->summary
		: (has_body ? n->body : TR("新通知", "New notification"));
	bool show_body = has_summary && has_body;
	if (app->notify_sum_lbl) gtk_label_set_text(GTK_LABEL(app->notify_sum_lbl), headline);
	if (app->notify_body_lbl) {
		gtk_label_set_text(GTK_LABEL(app->notify_body_lbl), show_body ? n->body : "");
		gtk_widget_set_visible(app->notify_body_lbl, show_body);
	}
	if (app->notify_icon) {
		GtkWidget *fallback = g_object_get_data(G_OBJECT(app->notify_icon),
			"ref-fallback");
		bool have_icon = notif_icon_resolvable(n->icon);
		if (have_icon) {
			GIcon *gi = notif_icon_for(n->icon);
			if (gi) {
				gtk_image_set_from_gicon(GTK_IMAGE(app->notify_icon), gi);
				g_object_unref(gi);
			} else {
				have_icon = false;
			}
		}
		if (have_icon) {
			gtk_widget_set_visible(app->notify_icon, TRUE);
			if (fallback) gtk_widget_set_visible(fallback, FALSE);
		} else {
			gtk_image_clear(GTK_IMAGE(app->notify_icon));
			gtk_widget_set_visible(app->notify_icon, FALSE);
			if (fallback) {
				gtk_widget_set_visible(fallback, TRUE);
				gtk_widget_queue_draw(fallback);
			}
		}
	}
	if (app->notify_actions_box) {
		GtkWidget *child;
		while ((child = gtk_widget_get_first_child(app->notify_actions_box)) != NULL) {
			gtk_box_remove(GTK_BOX(app->notify_actions_box), child);
		}
		int nbtn = 0;
		for (int i = 0; i < n->n_actions; i++) {
			if (strcmp(n->action_ids[i], "inline-reply") == 0) continue;
			const char *label = n->action_labels[i][0] ? n->action_labels[i] : n->action_ids[i];
			GtkWidget *b = gtk_button_new_with_label(label);
			gtk_widget_add_css_class(b, "ref-notify-chip");
			gtk_widget_set_focus_on_click(b, FALSE);
			ref_notif_cap_button_label(b, 16);
			g_object_set_data(G_OBJECT(b), "notif-id", GUINT_TO_POINTER(n->id));
			g_object_set_data_full(G_OBJECT(b), "notif-action",
				g_strdup(n->action_ids[i]), g_free);
			g_signal_connect(b, "clicked", G_CALLBACK(on_notif_action_clicked), app);
			gtk_box_append(GTK_BOX(app->notify_actions_box), b);
			nbtn++;
		}
		if (n->body[0]) {
			GtkWidget *copy = gtk_button_new_with_label(TR("复制", "Copy"));
			gtk_widget_add_css_class(copy, "ref-notify-chip");
			gtk_widget_set_focus_on_click(copy, FALSE);
			ref_notif_cap_button_label(copy, 12);
			g_object_set_data(G_OBJECT(copy), "notif-id", GUINT_TO_POINTER(n->id));
			g_signal_connect(copy, "clicked", G_CALLBACK(on_notif_copy_clicked), app);
			gtk_box_append(GTK_BOX(app->notify_actions_box), copy);
			nbtn++;
		}
		gtk_widget_set_visible(app->notify_actions_box, nbtn > 0);
	}
	if (app->notify_reply_box) {
		gtk_widget_set_visible(app->notify_reply_box, n->has_reply);
		if (app->notify_reply_entry) {
			gtk_editable_set_text(GTK_EDITABLE(app->notify_reply_entry), "");
			gtk_entry_set_placeholder_text(GTK_ENTRY(app->notify_reply_entry),
				n->reply_placeholder[0] ? n->reply_placeholder : TR("输入回复…", "Type a reply…"));
		}
		if (app->notify_reply_send) {
			gtk_button_set_label(GTK_BUTTON(app->notify_reply_send),
				n->reply_submit_label[0] ? n->reply_submit_label : TR("发送", "Send"));
			ref_notif_cap_button_label(app->notify_reply_send, 12);
		}
	}
	notif_ui_update_countdown(app);
}

static void notif_dismiss(struct bar_app *app, guint32 id, guint32 reason) {
	if (!app || !app->notifications) return;
	guint idx = 0;
	bool found = false;
	for (guint i = 0; i < app->notifications->len; i++) {
		struct kasumi_notif *n = g_ptr_array_index(app->notifications, i);
		if (n && n->id == id) {
			idx = i;
			found = true;
			break;
		}
	}
	if (!found) return;
	notif_emit_signal(app, "NotificationClosed", g_variant_new("(uu)", id, reason));
	g_ptr_array_remove_index(app->notifications, idx);
	if (app->shown_notif_id == id) {
		struct kasumi_notif *next = notif_newest(app);
		app->shown_notif_id = next ? next->id : 0;
		if (next) notif_show_newest(app);
		else notif_finish(app);
	}
}

static void notif_finish(struct bar_app *app) {
	app->shown_notif_id = 0;
	app->notif_current_has_reply = false;
	enum island_page prev = app->notif_prev_page;
	app->notif_prev_page = ISLAND_NONE;
	if (app->island_page == ISLAND_NOTIFY) {
		if (prev != ISLAND_NONE && prev != ISLAND_NOTIFY) {
			bool hover = app->notif_prev_opened_by_hover;
			app->notif_prev_opened_by_hover = false;
			show_island(app, prev, NULL);
			if (hover) {
				app->island_opened_by_hover = true;
				island_schedule_leave(app);
			}
		} else {
			app->notif_prev_opened_by_hover = false;
			hide_island(app);
		}
		if (!app->island_pinned) ipc_send(app, "RESTORE_FOCUS\n");
	}
}

static void notif_show_newest(struct bar_app *app) {
	if (call_card_visible(app)) return;
	struct kasumi_notif *n = notif_newest(app);
	if (!n) {
		notif_finish(app);
		return;
	}
	bool from_device = (app->island_page == ISLAND_DEVICE);
	if (from_device) {
		device_events_cancel(app);
		app->device_prev_page = ISLAND_NONE;
		app->device_prev_opened_by_hover = false;
	}
	app->shown_notif_id = n->id;
	app->notif_current_has_reply = n->has_reply;
	if (app->island_fs_hidden) return;
	if (from_device) {
		app->notif_prev_page = ISLAND_NONE;
		app->notif_prev_opened_by_hover = false;
	} else if (app->island_page != ISLAND_NOTIFY &&
			(app->island_phase == ANIM_OPEN || app->island_phase == ANIM_OPENING)) {
		app->notif_prev_page = app->island_page;
		app->notif_prev_opened_by_hover = app->island_opened_by_hover;
	} else if (app->island_phase == ANIM_HIDDEN || app->island_phase == ANIM_CLOSING) {
		app->notif_prev_page = ISLAND_NONE;
		app->notif_prev_opened_by_hover = false;
	}
	notif_ui_rebuild(app);
	show_island(app, ISLAND_NOTIFY, NULL);
}

static void notifications_dismiss_current(struct bar_app *app) {
	if (app && app->shown_notif_id) notif_dismiss(app, app->shown_notif_id, 2);
}

static void notifications_tick(struct bar_app *app) {
	if (!app || !app->notifications) return;
	gint64 now = g_get_monotonic_time();
	for (;;) {
		guint32 expired_id = 0;
		for (guint i = 0; i < app->notifications->len; i++) {
			struct kasumi_notif *n = g_ptr_array_index(app->notifications, i);
			if (n && n->expire_us > 0 && now >= n->expire_us) {
				expired_id = n->id;
				break;
			}
		}
		if (expired_id == 0) break;
		notif_dismiss(app, expired_id, 1);
	}
	notif_ui_update_countdown(app);
}

static guint32 notifications_add(struct bar_app *app, const char *app_name,
		guint32 replaces_id, const char *app_icon, const char *summary,
		const char *body, GVariant *actions, GVariant *hints,
		gint32 expire_timeout) {
	if (!app->notifications) {
		app->notifications = g_ptr_array_new_with_free_func(notif_free);
	}
	guint32 id = replaces_id ? replaces_id : ++app->next_notif_id;
	if (id == 0) id = ++app->next_notif_id;
	if (id > app->next_notif_id) app->next_notif_id = id;
	if (replaces_id) {
		for (guint i = 0; i < app->notifications->len; i++) {
			struct kasumi_notif *old = g_ptr_array_index(app->notifications, i);
			if (old && old->id == replaces_id) {
				g_ptr_array_remove_index(app->notifications, i);
				break;
			}
		}
	}
	struct kasumi_notif *n = g_new0(struct kasumi_notif, 1);
	n->id = id;
	n->app_name = g_strdup(app_name ? app_name : "");
	n->icon = g_strdup(app_icon ? app_icon : "");
	n->summary = g_strdup(summary ? summary : "");
	n->body = g_strdup(body ? body : "");
	n->reply_placeholder = g_strdup("");
	n->reply_submit_label = g_strdup("");
	if (actions) {
		gchar **acts = g_variant_dup_strv(actions, NULL);
		for (int i = 0; acts && acts[i]; i += 2) {
			const char *aid = acts[i];
			const char *alabel = acts[i + 1] ? acts[i + 1] : acts[i];
			n->action_ids = g_renew(char *, n->action_ids, n->n_actions + 1);
			n->action_labels = g_renew(char *, n->action_labels, n->n_actions + 1);
			n->action_ids[n->n_actions] = g_strdup(aid ? aid : "");
			n->action_labels[n->n_actions] = g_strdup(alabel ? alabel : "");
			if (aid && strcmp(aid, "inline-reply") == 0) n->has_reply = true;
			n->n_actions++;
		}
		g_strfreev(acts);
	}
	if (hints) {
		GVariantIter it;
		g_variant_iter_init(&it, hints);
		const char *key = NULL;
		GVariant *val = NULL;
		while (g_variant_iter_next(&it, "{&sv}", &key, &val)) {
			if (g_variant_is_of_type(val, G_VARIANT_TYPE_STRING)) {
				const char *s = g_variant_get_string(val, NULL);
				if (strcmp(key, "x-kde-reply-placeholder-text") == 0) {
					g_free(n->reply_placeholder);
					n->reply_placeholder = g_strdup(s);
				} else if (strcmp(key, "x-kde-reply-submit-button-text") == 0) {
					g_free(n->reply_submit_label);
					n->reply_submit_label = g_strdup(s);
				} else if ((strcmp(key, "image-path") == 0 ||
							strcmp(key, "image_path") == 0) && !n->icon[0]) {
					g_free(n->icon);
					n->icon = g_strdup(s);
				} else if (strcmp(key, "desktop-entry") == 0 && !n->app_name[0]) {
					g_free(n->app_name);
					n->app_name = g_strdup(s);
				}
			}
			g_variant_unref(val);
			val = NULL;
		}
	}
	gint32 exp = expire_timeout;
	if (exp < 0) exp = 5000;
	n->expire_us = (exp > 0) ? (g_get_monotonic_time() + (gint64)exp * 1000) : 0;
	g_ptr_array_add(app->notifications, n);
	bool started_call = call_try_start_from_notification(app, n);
	if (!started_call && !call_card_visible(app)) notif_show_newest(app);
	return id;
}

static void on_notif_method_call(GDBusConnection *conn, const gchar *sender,
		const gchar *object_path, const gchar *interface_name,
		const gchar *method_name, GVariant *parameters,
		GDBusMethodInvocation *invocation, gpointer user_data) {
	(void)conn;
	(void)sender;
	(void)object_path;
	(void)interface_name;
	struct bar_app *app = user_data;
	if (strcmp(method_name, "Notify") == 0) {
		const char *app_name = "";
		const char *app_icon = "";
		const char *summary = "";
		const char *body = "";
		guint32 replaces_id = 0;
		gint32 expire_timeout = -1;
		GVariant *actions = NULL;
		GVariant *hints = NULL;
		g_variant_get(parameters, "(&su&s&s&s@as@a{sv}i)",
			&app_name, &replaces_id, &app_icon, &summary, &body,
			&actions, &hints, &expire_timeout);
		guint32 id = notifications_add(app, app_name, replaces_id, app_icon,
			summary, body, actions, hints, expire_timeout);
		if (actions) g_variant_unref(actions);
		if (hints) g_variant_unref(hints);
		g_dbus_method_invocation_return_value(invocation, g_variant_new("(u)", id));
	} else if (strcmp(method_name, "CloseNotification") == 0) {
		guint32 id = 0;
		g_variant_get(parameters, "(u)", &id);
		notif_dismiss(app, id, 3);
		g_dbus_method_invocation_return_value(invocation, NULL);
	} else if (strcmp(method_name, "GetCapabilities") == 0) {
		const gchar *caps[] = {
			"body", "actions", "icon-static", "inline-reply", NULL
		};
		g_dbus_method_invocation_return_value(invocation, g_variant_new("(^as)", caps));
	} else if (strcmp(method_name, "GetServerInformation") == 0) {
		g_dbus_method_invocation_return_value(invocation,
			g_variant_new("(ssss)", "kasumi", "SH70", "1.0", "1.2"));
	} else {
		g_dbus_method_invocation_return_dbus_error(invocation,
			"org.freedesktop.DBus.Error.UnknownMethod", "Unknown method");
	}
}

static const GDBusInterfaceVTable notif_vtable = {
	.method_call = on_notif_method_call,
};

static const char notif_introspection_xml[] =
	"<node>"
	"<interface name='org.freedesktop.Notifications'>"
	"<method name='Notify'>"
	"<arg type='s' name='app_name' direction='in'/>"
	"<arg type='u' name='replaces_id' direction='in'/>"
	"<arg type='s' name='app_icon' direction='in'/>"
	"<arg type='s' name='summary' direction='in'/>"
	"<arg type='s' name='body' direction='in'/>"
	"<arg type='as' name='actions' direction='in'/>"
	"<arg type='a{sv}' name='hints' direction='in'/>"
	"<arg type='i' name='expire_timeout' direction='in'/>"
	"<arg type='u' name='id' direction='out'/>"
	"</method>"
	"<method name='CloseNotification'>"
	"<arg type='u' name='id' direction='in'/>"
	"</method>"
	"<method name='GetCapabilities'>"
	"<arg type='as' name='capabilities' direction='out'/>"
	"</method>"
	"<method name='GetServerInformation'>"
	"<arg type='s' name='name' direction='out'/>"
	"<arg type='s' name='vendor' direction='out'/>"
	"<arg type='s' name='version' direction='out'/>"
	"<arg type='s' name='spec_version' direction='out'/>"
	"</method>"
	"<signal name='NotificationClosed'>"
	"<arg type='u' name='id'/>"
	"<arg type='u' name='reason'/>"
	"</signal>"
	"<signal name='ActionInvoked'>"
	"<arg type='u' name='id'/>"
	"<arg type='s' name='action_key'/>"
	"</signal>"
	"<signal name='NotificationReplied'>"
	"<arg type='u' name='id'/>"
	"<arg type='s' name='text'/>"
	"</signal>"
	"</interface>"
	"</node>";

static void on_notif_bus_acquired(GDBusConnection *conn, const gchar *name,
		gpointer user_data) {
	(void)name;
	struct bar_app *app = user_data;
	GError *err = NULL;
	GDBusNodeInfo *info = g_dbus_node_info_new_for_xml(notif_introspection_xml, &err);
	if (!info) {
		if (err) g_error_free(err);
		return;
	}
	app->notif_conn = g_object_ref(conn);
	app->notif_reg_id = g_dbus_connection_register_object(conn,
		"/org/freedesktop/Notifications", info->interfaces[0],
		&notif_vtable, app, NULL, &err);
	app->notif_server_ready = (app->notif_reg_id != 0);
	g_dbus_node_info_unref(info);
	if (err) g_clear_error(&err);
}

static void on_notif_name_acquired(GDBusConnection *conn, const gchar *name,
		gpointer user_data) {
	(void)conn;
	(void)name;
	struct bar_app *app = user_data;
	app->notif_name_owned = true;
}

static void on_notif_name_lost(GDBusConnection *conn, const gchar *name,
		gpointer user_data) {
	(void)conn;
	(void)name;
	struct bar_app *app = user_data;
	app->notif_name_owned = false;
}

static void notif_server_init(struct bar_app *app) {
	app->notif_bus_id = g_bus_own_name(G_BUS_TYPE_SESSION,
		"org.freedesktop.Notifications", G_BUS_NAME_OWNER_FLAGS_NONE,
		on_notif_bus_acquired, on_notif_name_acquired, on_notif_name_lost,
		app, NULL);
}

/* --- Incoming calls (notification actions + PipeWire stream heuristic) --- */

static const char *const CALL_APP_PATTERNS[] = {
	"signal", "telegram", "whatsapp", NULL
};
static const char *const CALL_ACCEPT_WORDS[] = {
	"accept", "answer", "接听", "接聽", "kabul", "cevapla", NULL
};
static const char *const CALL_DECLINE_WORDS[] = {
	"decline", "reject", "hangup", "拒接", "挂断", "挂斷", "拒绝", "拒絕",
	"reddet", "kapat", NULL
};
static const char *const CALL_CONTEXT_WORDS[] = {
	"call", "calling", "ringing", "来电", "來電", "通话", "通話",
	"语音", "語音", "arama", NULL
};

static bool call_match_words(const char *haystack, const char *const *words) {
	if (!haystack) return false;
	char *low = g_utf8_strdown(haystack, -1);
	bool hit = false;
	for (int i = 0; words && words[i]; i++) {
		if (strstr(low, words[i])) {
			hit = true;
			break;
		}
	}
	g_free(low);
	return hit;
}

static bool call_notification_matches(struct kasumi_notif *n, char *accept,
		size_t asz, char *decline, size_t dsz) {
	accept[0] = '\0';
	decline[0] = '\0';
	if (!n || n->n_actions <= 0) return false;
	if (!call_match_words(n->app_name, CALL_APP_PATTERNS)) return false;
	bool action_says_call = false;
	for (int i = 0; i < n->n_actions; i++) {
		GString *hay = g_string_new(n->action_ids[i]);
		g_string_append_c(hay, ' ');
		g_string_append(hay, n->action_labels[i]);
		bool acc = call_match_words(hay->str, CALL_ACCEPT_WORDS);
		bool dec = call_match_words(hay->str, CALL_DECLINE_WORDS);
		if (acc || dec) action_says_call = true;
		if (acc && !accept[0]) g_strlcpy(accept, n->action_ids[i], asz);
		else if (dec && !decline[0]) g_strlcpy(decline, n->action_ids[i], dsz);
		g_string_free(hay, TRUE);
	}
	bool context = call_match_words(n->summary, CALL_CONTEXT_WORDS) ||
		call_match_words(n->body, CALL_CONTEXT_WORDS);
	if (!action_says_call && !context) return false;
	if (!accept[0] && !decline[0]) {
		if (n->n_actions >= 2) {
			g_strlcpy(accept, n->action_ids[0], asz);
			g_strlcpy(decline, n->action_ids[1], dsz);
		} else if (n->n_actions == 1) {
			g_strlcpy(decline, n->action_ids[0], dsz);
		}
	}
	return true;
}

static bool call_is_ongoing(struct bar_app *app) {
	return app && (app->call_ringing || app->call_answering || app->call_active);
}

static bool call_card_visible(struct bar_app *app) {
	return call_is_ongoing(app) && !app->call_dismissed;
}

static gboolean on_call_card_tick(GtkWidget *widget, GdkFrameClock *clock,
		gpointer data) {
	(void)widget;
	struct bar_app *app = data;
	gint64 now = gdk_frame_clock_get_frame_time(clock);
	if (app->call_last_us > 0) {
		double dt = (double)(now - app->call_last_us) / 1000000.0;
		if (dt > 0.0 && dt < 0.5) app->call_phase += dt;
	}
	app->call_last_us = now;
	if (app->call_page) gtk_widget_queue_draw(app->call_page);
	return G_SOURCE_CONTINUE;
}

static void call_tick_ensure(struct bar_app *app) {
	if (app->call_tick_id == 0 && app->call_page) {
		app->call_last_us = 0;
		app->call_tick_id = gtk_widget_add_tick_callback(app->call_page,
			on_call_card_tick, app, NULL);
	}
}

static void call_tick_stop(struct bar_app *app) {
	if (app->call_tick_id && app->call_page) {
		gtk_widget_remove_tick_callback(app->call_page, app->call_tick_id);
	}
	app->call_tick_id = 0;
}

static void call_enter_page(struct bar_app *app) {
	if (!app) return;
	if (app->island_page == ISLAND_NOTIFY) {
		app->shown_notif_id = 0;
		app->notif_prev_page = ISLAND_NONE;
		app->notif_prev_opened_by_hover = false;
		app->call_prev_page = ISLAND_NONE;
		app->call_prev_opened_by_hover = false;
	} else if (app->island_page == ISLAND_DEVICE) {
		device_events_cancel(app);
		app->device_prev_page = ISLAND_NONE;
		app->device_prev_opened_by_hover = false;
		app->call_prev_page = ISLAND_NONE;
		app->call_prev_opened_by_hover = false;
	} else if (app->island_page != ISLAND_CALL) {
		if (app->island_phase == ANIM_OPEN || app->island_phase == ANIM_OPENING) {
			app->call_prev_page = app->island_page;
			app->call_prev_opened_by_hover = app->island_opened_by_hover;
		} else if (app->island_phase == ANIM_HIDDEN || app->island_phase == ANIM_CLOSING) {
			app->call_prev_page = ISLAND_NONE;
			app->call_prev_opened_by_hover = false;
		}
	}
	call_tick_ensure(app);
	show_island(app, ISLAND_CALL, NULL);
}

static void call_finish(struct bar_app *app) {
	if (!app) return;
	if (app->call_notif_id) {
		guint32 id = app->call_notif_id;
		app->call_notif_id = 0;
		notif_dismiss(app, id, 2);
	}
	app->call_ringing = false;
	app->call_answering = false;
	app->call_active = false;
	app->call_dismissed = false;
	app->call_app[0] = '\0';
	app->call_title[0] = '\0';
	app->call_accept_id[0] = '\0';
	app->call_decline_id[0] = '\0';
	app->call_ring_deadline = 0;
	app->call_connect_deadline = 0;
	app->call_start_us = 0;
	call_tick_stop(app);
	if (app->island_page == ISLAND_CALL) {
		enum island_page prev = app->call_prev_page;
		bool hover = app->call_prev_opened_by_hover;
		app->call_prev_page = ISLAND_NONE;
		app->call_prev_opened_by_hover = false;
		if (prev != ISLAND_NONE && prev != ISLAND_CALL &&
				prev != ISLAND_NOTIFY && prev != ISLAND_DEVICE) {
			show_island(app, prev, NULL);
			if (hover) {
				app->island_opened_by_hover = true;
				island_schedule_leave(app);
			}
		} else {
			hide_island(app);
		}
		ipc_send(app, "RESTORE_FOCUS\n");
	}
	if (app->call_page) gtk_widget_queue_draw(app->call_page);
}

static void call_answer(struct bar_app *app) {
	if (!app || !app->call_ringing) return;
	if (app->call_accept_id[0] && app->call_notif_id) {
		notif_emit_signal(app, "ActionInvoked",
			g_variant_new("(us)", app->call_notif_id, app->call_accept_id));
	}
	app->call_ringing = false;
	app->call_answering = true;
	app->call_ring_deadline = 0;
	app->call_connect_deadline = g_get_monotonic_time() + 15 * G_USEC_PER_SEC;
	call_enter_page(app);
	if (app->call_page) gtk_widget_queue_draw(app->call_page);
}

static void call_reject(struct bar_app *app) {
	if (!app) return;
	if (app->call_decline_id[0] && app->call_notif_id) {
		notif_emit_signal(app, "ActionInvoked",
			g_variant_new("(us)", app->call_notif_id, app->call_decline_id));
	}
	call_finish(app);
}

static void call_dismiss_card(struct bar_app *app) {
	if (!app || !call_is_ongoing(app)) return;
	app->call_ringing = false;
	app->call_answering = false;
	app->call_ring_deadline = 0;
	app->call_connect_deadline = 0;
	app->call_dismissed = true;
	if (app->call_notif_id) {
		guint32 id = app->call_notif_id;
		app->call_notif_id = 0;
		notif_dismiss(app, id, 2);
	}
	call_tick_stop(app);
	if (app->island_page == ISLAND_CALL) {
		enum island_page prev = app->call_prev_page;
		bool hover = app->call_prev_opened_by_hover;
		app->call_prev_page = ISLAND_NONE;
		app->call_prev_opened_by_hover = false;
		if (prev != ISLAND_NONE && prev != ISLAND_CALL &&
				prev != ISLAND_NOTIFY && prev != ISLAND_DEVICE) {
			show_island(app, prev, NULL);
			if (hover) {
				app->island_opened_by_hover = true;
				island_schedule_leave(app);
			}
		} else {
			hide_island(app);
		}
	}
}

static void call_tick(struct bar_app *app) {
	if (!app) return;
	gint64 now = g_get_monotonic_time();
	if (app->call_ringing && app->call_ring_deadline > 0 &&
			now >= app->call_ring_deadline && !app->call_active) {
		call_finish(app);
		return;
	}
	if (app->call_answering && app->call_connect_deadline > 0 &&
			now >= app->call_connect_deadline && !app->call_active) {
		call_finish(app);
		return;
	}
	if (app->island_page == ISLAND_CALL && app->call_page) {
		gtk_widget_queue_draw(app->call_page);
	}
}

static bool call_try_start_from_notification(struct bar_app *app,
		struct kasumi_notif *n) {
	if (!app || !n) return false;
	char accept[160] = {0}, decline[160] = {0};
	if (!call_notification_matches(n, accept, sizeof(accept), decline, sizeof(decline))) {
		return false;
	}
	if (call_is_ongoing(app)) return true;
	app->call_ringing = true;
	app->call_answering = false;
	app->call_active = false;
	app->call_dismissed = false;
	app->call_start_us = 0;
	app->call_notif_id = n->id;
	n->expire_us = 0;
	g_strlcpy(app->call_app, n->app_name, sizeof(app->call_app));
	g_strlcpy(app->call_title, n->summary, sizeof(app->call_title));
	g_strlcpy(app->call_accept_id, accept, sizeof(app->call_accept_id));
	g_strlcpy(app->call_decline_id, decline, sizeof(app->call_decline_id));
	app->call_ring_deadline = g_get_monotonic_time() + 35 * G_USEC_PER_SEC;
	app->call_connect_deadline = 0;
	call_enter_page(app);
	if (app->call_page) gtk_widget_queue_draw(app->call_page);
	return true;
}

static void call_update_pipewire(struct bar_app *app, const char *app_name) {
	if (!app) return;
	bool now_active = app_name && app_name[0];
	bool old_active = app->call_active;
	if (now_active) {
		bool state_changed = app->call_ringing || app->call_answering;
		app->call_ringing = false;
		app->call_answering = false;
		app->call_ring_deadline = 0;
		app->call_connect_deadline = 0;
		app->call_active = true;
		if (!old_active) {
			app->call_dismissed = false;
			app->call_start_us = g_get_monotonic_time();
			if (!app->call_app[0]) {
				g_strlcpy(app->call_app, app_name, sizeof(app->call_app));
				if (app->call_app[0]) {
					app->call_app[0] = (char)g_ascii_toupper(app->call_app[0]);
				}
			}
			if (!app->call_title[0]) {
				g_strlcpy(app->call_title, TR("语音通话", "Voice call"),
					sizeof(app->call_title));
			}
			call_enter_page(app);
		} else if (state_changed) {
			call_enter_page(app);
		} else if (call_card_visible(app) && app->island_page != ISLAND_CALL) {
			call_enter_page(app);
		}
		if (app->call_page) gtk_widget_queue_draw(app->call_page);
	} else if (old_active) {
		app->call_active = false;
		call_finish(app);
	}
}

static void on_call_card_pressed(GtkGestureClick *gesture, int n_press,
		double x, double y, gpointer data) {
	(void)gesture;
	(void)n_press;
	struct bar_app *app = data;
	if (!app || !app->call_page) return;
	double w = (double)gtk_widget_get_width(app->call_page);
	double h = (double)gtk_widget_get_height(app->call_page);
	if (w < 40.0 || h < 40.0) return;
	if (x >= w - 44.0 && y <= 40.0) {
		call_dismiss_card(app);
		return;
	}
	bool big = app->call_ringing && !app->call_answering;
	if (!big) return;
	double ax = w * 0.5 - 52.0;
	double dx = w * 0.5 + 52.0;
	double by = h - 64.0;
	double dax = x - ax, day = y - by;
	double ddx = x - dx, ddy = y - by;
	if (dax * dax + day * day <= 28.0 * 28.0) {
		if (app->call_accept_id[0]) call_answer(app);
	} else if (ddx * ddx + ddy * ddy <= 28.0 * 28.0) {
		if (app->call_decline_id[0]) call_reject(app);
	}
}

/* --- Privacy indicators: microphone / camera on/off cards --- */

struct device_event {
	int type; /* 1 = microphone, 2 = camera */
	bool on;
};

static void device_event_free(gpointer data) {
	g_free(data);
}

static void device_events_clear(struct bar_app *app) {
	if (app && app->device_events) g_ptr_array_set_size(app->device_events, 0);
}

static void device_events_cancel(struct bar_app *app) {
	if (!app) return;
	app->device_event_active = false;
	app->device_event_until_us = 0;
	device_events_clear(app);
}

static void device_event_present_next(struct bar_app *app) {
	if (app->device_event_active) return;
	if (!app->device_events || app->device_events->len == 0) return;
	if (app->island_fs_hidden) {
		device_events_clear(app);
		return;
	}
	struct device_event *ev = g_ptr_array_steal_index(app->device_events, 0);
	if (!ev) return;
	app->device_event_active = true;
	app->device_event_type = ev->type;
	app->device_event_on = ev->on;
	g_free(ev);
	app->device_event_until_us = g_get_monotonic_time() + 2800 * 1000;
	bool from_notify = (app->island_page == ISLAND_NOTIFY);
	if (from_notify) {
		app->shown_notif_id = 0;
		app->notif_prev_page = ISLAND_NONE;
		app->notif_prev_opened_by_hover = false;
		app->device_prev_page = ISLAND_NONE;
		app->device_prev_opened_by_hover = false;
	} else if (app->island_page != ISLAND_DEVICE &&
			(app->island_phase == ANIM_OPEN || app->island_phase == ANIM_OPENING)) {
		app->device_prev_page = app->island_page;
		app->device_prev_opened_by_hover = app->island_opened_by_hover;
	} else if (app->island_phase == ANIM_HIDDEN || app->island_phase == ANIM_CLOSING) {
		app->device_prev_page = ISLAND_NONE;
		app->device_prev_opened_by_hover = false;
	}
	if (app->device_page) gtk_widget_queue_draw(app->device_page);
	show_island(app, ISLAND_DEVICE, NULL);
}

static void device_event_push(struct bar_app *app, int type, bool on) {
	if (!app) return;
	if (call_card_visible(app)) return;
	if (!app->device_events) {
		app->device_events = g_ptr_array_new_with_free_func(device_event_free);
	}
	struct device_event *ev = g_new0(struct device_event, 1);
	ev->type = type;
	ev->on = on;
	g_ptr_array_add(app->device_events, ev);
	while (app->device_events->len > 8) {
		g_ptr_array_remove_index(app->device_events, 0);
	}
	if (!app->device_event_active) device_event_present_next(app);
}

static void device_event_finish(struct bar_app *app) {
	app->device_event_active = false;
	app->device_event_until_us = 0;
	if (app->island_fs_hidden) {
		device_events_clear(app);
		app->device_prev_page = ISLAND_NONE;
		app->device_prev_opened_by_hover = false;
		if (app->island_page == ISLAND_DEVICE) hide_island(app);
		return;
	}
	if (app->device_events && app->device_events->len > 0) {
		device_event_present_next(app);
		return;
	}
	enum island_page prev = app->device_prev_page;
	bool hover = app->device_prev_opened_by_hover;
	app->device_prev_page = ISLAND_NONE;
	app->device_prev_opened_by_hover = false;
	if (prev != ISLAND_NONE && prev != ISLAND_DEVICE && prev != ISLAND_NOTIFY) {
		show_island(app, prev, NULL);
		if (hover) {
			app->island_opened_by_hover = true;
			island_schedule_leave(app);
		}
	} else if (app->island_page == ISLAND_DEVICE) {
		hide_island(app);
	}
}

static void device_events_tick(struct bar_app *app) {
	if (!app || !app->device_event_active) return;
	if (g_get_monotonic_time() < app->device_event_until_us) return;
	device_event_finish(app);
}

static void device_event_dismiss_current(struct bar_app *app) {
	if (!app || !app->device_event_active) return;
	device_events_clear(app);
	device_event_finish(app);
}

/* --- Per-app volume mixer (PipeWire/PulseAudio sink inputs) --- */

struct app_stream {
	char name[80];
	char binary[80];
	char indexes[192];
	int volume;
	bool muted;
	bool active;
};

static void app_stream_free(gpointer data) {
	g_free(data);
}

static void on_app_mixer_done(GObject *src, GAsyncResult *res, gpointer user_data) {
	struct bar_app *app = user_data;
	app->mixer_busy = false;
	char *out = NULL;
	if (!g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &out, NULL, NULL) ||
			!out) {
		g_free(out);
		return;
	}
	if (app->mixer_drag_row >= 0) {
		g_free(out);
		return;
	}
	GPtrArray *new_list = g_ptr_array_new_with_free_func(app_stream_free);
	char **lines = g_strsplit(out, "\n", -1);
	for (int i = 0; lines && lines[i]; i++) {
		if (!lines[i][0]) continue;
		char **cols = g_strsplit(lines[i], "\t", 6);
		if (cols && g_strv_length(cols) >= 5) {
			const char *idx = cols[0];
			const char *name = cols[1][0] ? cols[1] : "?";
			int vol = atoi(cols[2]);
			bool muted = strcmp(cols[3], "yes") == 0;
			bool active = strcmp(cols[4], "no") == 0;
			struct app_stream *s = NULL;
			for (guint k = 0; k < new_list->len; k++) {
				struct app_stream *cand = g_ptr_array_index(new_list, k);
				if (strcmp(cand->name, name) == 0) {
					s = cand;
					break;
				}
			}
			if (!s) {
				s = g_new0(struct app_stream, 1);
				g_strlcpy(s->name, name, sizeof(s->name));
				if (cols[5] && cols[5][0]) {
					g_strlcpy(s->binary, cols[5], sizeof(s->binary));
				}
				s->volume = vol;
				s->muted = muted;
				s->active = active;
				g_ptr_array_add(new_list, s);
			} else {
				if (vol > s->volume) s->volume = vol;
				s->muted = s->muted && muted;
				s->active = s->active || active;
			}
			if (idx[0]) {
				size_t used = strlen(s->indexes);
				size_t need = strlen(idx) + (used ? 1 : 0);
				if (used + need < sizeof(s->indexes)) {
					if (used) strcat(s->indexes, " ");
					strcat(s->indexes, idx);
				}
			}
		}
		g_strfreev(cols);
	}
	g_strfreev(lines);
	g_free(out);
	if (app->app_streams) g_ptr_array_unref(app->app_streams);
	app->app_streams = new_list;
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void app_mixer_poll(struct bar_app *app) {
	if (app->mixer_busy) return;
	const char *cmd =
		"pactl list sink-inputs 2>/dev/null | awk '"
		"function unq(s){sub(/^[^=]*= \"/,\"\",s); sub(/\"$/,\"\",s); return s} "
		"function emit(){if(idx==\"\")return; if(name==\"\")name=bin; if(name==\"\")name=\"?\"; "
		"printf \"%s\\t%s\\t%d\\t%s\\t%s\\t%s\\n\",idx,name,vol,mute,cork,bin; idx=\"\"} "
		"/^Sink Input #/{emit(); idx=substr($3,2); name=\"\"; bin=\"\"; vol=0; mute=\"no\"; cork=\"no\"; next} "
		"idx==\"\"{next} "
		"/^[[:space:]]*Corked:/{cork=$2; next} "
		"/^[[:space:]]*Mute:/{mute=$2; next} "
		"/^[[:space:]]*Volume:/{if(match($0,/[0-9]+%/))vol=substr($0,RSTART,RLENGTH-1); next} "
		"/application\\.name = /{name=unq($0); next} "
		"/application\\.process\\.binary = /{bin=unq($0); next} "
		"END{emit()}'";
	const char *const argv[] = {"/bin/sh", "-c", cmd, NULL};
	GSubprocess *proc = g_subprocess_newv(argv,
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
	if (!proc) return;
	app->mixer_busy = true;
	g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_app_mixer_done, app);
	g_object_unref(proc);
}

static void app_mixer_apply_volume(struct bar_app *app, struct app_stream *s,
		int pct, bool force) {
	if (!s) return;
	pct = clamp_int(pct, 0, 100);
	s->volume = pct;
	if (!force) {
		gint64 now = g_get_monotonic_time();
		if (now - app->mixer_last_cmd_us < 120000) return;
		app->mixer_last_cmd_us = now;
	} else {
		app->mixer_last_cmd_us = g_get_monotonic_time();
	}
	char pctbuf[16];
	snprintf(pctbuf, sizeof(pctbuf), "%d%%", pct);
	char *copy = g_strdup(s->indexes);
	for (char *tok = strtok(copy, " "); tok; tok = strtok(NULL, " ")) {
		if (!tok[0]) continue;
		bool digits = true;
		for (const char *p = tok; *p; p++) {
			if (!g_ascii_isdigit(*p)) {
				digits = false;
				break;
			}
		}
		if (!digits) continue;
		const char *argv[] = {"pactl", "set-sink-input-volume", tok, pctbuf, NULL};
		run_fire_and_forget(argv);
	}
	g_free(copy);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void app_mixer_apply_mute(struct bar_app *app, struct app_stream *s, bool muted) {
	if (!s) return;
	s->muted = muted;
	char *copy = g_strdup(s->indexes);
	for (char *tok = strtok(copy, " "); tok; tok = strtok(NULL, " ")) {
		if (!tok[0]) continue;
		bool digits = true;
		for (const char *p = tok; *p; p++) {
			if (!g_ascii_isdigit(*p)) {
				digits = false;
				break;
			}
		}
		if (!digits) continue;
		const char *argv[] = {"pactl", "set-sink-input-mute", tok,
			muted ? "1" : "0", NULL};
		run_fire_and_forget(argv);
	}
	g_free(copy);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static int di_mixer_row_at(struct bar_app *app, double y) {
	if (!app || app->media_panel_mode != 1 || !app->app_streams) return -1;
	double row_y = 54.0, row_h = 44.0;
	if (y < row_y) return -1;
	int idx = (int)((y - row_y) / row_h);
	int h = app->hub_media_area ? gtk_widget_get_height(app->hub_media_area) : 0;
	int max_rows = (int)(((double)h - row_y - 12.0) / row_h);
	if (max_rows < 1) max_rows = 1;
	if (idx < 0 || idx >= max_rows) return -1;
	if (idx >= (int)app->app_streams->len) return -1;
	return idx;
}

static void di_mixer_press(struct bar_app *app, double x, double y) {
	app->mixer_drag_row = -1;
	int idx = di_mixer_row_at(app, y);
	if (idx < 0) return;
	struct app_stream *s = g_ptr_array_index(app->app_streams, idx);
	int w = app->hub_media_area ? gtk_widget_get_width(app->hub_media_area) : 0;
	if (w <= 0) return;
	if (x >= (double)w - 60.0 && x <= (double)w - 14.0) {
		app_mixer_apply_mute(app, s, !s->muted);
		return;
	}
	double bx = 212.0, bw = fmax(60.0, (double)w - bx - 112.0);
	if (x >= bx - 8.0 && x <= bx + bw + 8.0) {
		double frac = clamp_d((x - bx) / bw, 0.0, 1.0);
		app->mixer_drag_row = idx;
		app_mixer_apply_volume(app, s, (int)lround(frac * 100.0), true);
	}
}

static void di_mixer_drag(struct bar_app *app, double x) {
	if (app->mixer_drag_row < 0 || !app->app_streams ||
			app->mixer_drag_row >= (int)app->app_streams->len) {
		return;
	}
	int w = app->hub_media_area ? gtk_widget_get_width(app->hub_media_area) : 0;
	if (w <= 0) return;
	double frac = clamp_d((x - 206.0) / ((double)w - 92.0 - 206.0), 0.0, 1.0);
	struct app_stream *s = g_ptr_array_index(app->app_streams, app->mixer_drag_row);
	app_mixer_apply_volume(app, s, (int)lround(frac * 100.0), false);
}

static void di_mixer_drag_end(struct bar_app *app) {
	if (app->mixer_drag_row < 0) return;
	if (app->app_streams && app->mixer_drag_row < (int)app->app_streams->len) {
		struct app_stream *s = g_ptr_array_index(app->app_streams, app->mixer_drag_row);
		app_mixer_apply_volume(app, s, s->volume, true);
	}
	app->mixer_drag_row = -1;
}

/* --- Up-next play queue (MPRIS TrackList, via GDBus) --- */

struct queue_track {
	char id[160];
	char title[200];
	char artist[160];
};

struct queue_result {
	bool supported;
	GPtrArray *tracks;
};

struct queue_job {
	char player[128];
};

static void queue_result_free(gpointer data) {
	struct queue_result *r = data;
	if (!r) return;
	if (r->tracks) g_ptr_array_unref(r->tracks);
	g_free(r);
}

static void queue_fetch_thread(GTask *task, gpointer source, gpointer task_data,
		GCancellable *cancellable) {
	(void)source;
	struct queue_job *job = task_data;
	struct queue_result *result = g_new0(struct queue_result, 1);
	result->supported = false;
	result->tracks = g_ptr_array_new_with_free_func(g_free);
	GError *err = NULL;
	GDBusConnection *conn = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &err);
	if (!conn) {
		if (err) g_error_free(err);
		g_task_return_pointer(task, result, queue_result_free);
		return;
	}
	char *bus = g_strdup_printf("org.mpris.MediaPlayer2.%s", job->player);
	GVariant *res = g_dbus_connection_call_sync(conn, bus, "/org/mpris/MediaPlayer2",
		"org.freedesktop.DBus.Properties", "Get",
		g_variant_new("(ss)", "org.mpris.MediaPlayer2", "HasTrackList"),
		G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 1000, cancellable, &err);
	bool has_list = false;
	if (res) {
		GVariant *v = NULL;
		g_variant_get(res, "(v)", &v);
		if (v && g_variant_is_of_type(v, G_VARIANT_TYPE_BOOLEAN)) {
			has_list = g_variant_get_boolean(v);
		}
		if (v) g_variant_unref(v);
		g_variant_unref(res);
	} else if (err) {
		g_clear_error(&err);
	}
	result->supported = has_list;
	if (has_list) {
		res = g_dbus_connection_call_sync(conn, bus, "/org/mpris/MediaPlayer2",
			"org.freedesktop.DBus.Properties", "Get",
			g_variant_new("(ss)", "org.mpris.MediaPlayer2.TrackList", "Tracks"),
			G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 1000, cancellable, &err);
		const gchar **paths = NULL;
		gsize npaths = 0;
		GVariant *tracks_v = NULL;
		if (res) {
			g_variant_get(res, "(v)", &tracks_v);
			if (tracks_v && g_variant_is_of_type(tracks_v, G_VARIANT_TYPE("ao"))) {
				paths = g_variant_get_objv(tracks_v, &npaths);
			}
		} else if (err) {
			g_clear_error(&err);
		}
		if (paths && npaths > 0) {
			GVariantBuilder b;
			g_variant_builder_init(&b, G_VARIANT_TYPE("ao"));
			gsize upto = npaths < 50 ? npaths : 50;
			for (gsize i = 0; i < upto; i++) {
				g_variant_builder_add(&b, "o", paths[i]);
			}
			GVariant *ao = g_variant_builder_end(&b);
			GVariant *children[1] = {ao};
			GVariant *params = g_variant_new_tuple(children, 1);
			GVariant *meta = g_dbus_connection_call_sync(conn, bus,
				"/org/mpris/MediaPlayer2",
				"org.mpris.MediaPlayer2.TrackList", "GetTracksMetadata",
				params, G_VARIANT_TYPE("(aa{sv})"), G_DBUS_CALL_FLAGS_NONE,
				2000, cancellable, &err);
			if (meta) {
				GVariant *arr = g_variant_get_child_value(meta, 0);
				gsize n = g_variant_n_children(arr);
				for (gsize i = 0; i < n; i++) {
					GVariant *dict = g_variant_get_child_value(arr, i);
					struct queue_track *t = g_new0(struct queue_track, 1);
					GVariant *tv = g_variant_lookup_value(dict,
						"xesam:title", G_VARIANT_TYPE_STRING);
					if (tv) {
						g_strlcpy(t->title, g_variant_get_string(tv, NULL),
							sizeof(t->title));
						g_variant_unref(tv);
					}
					GVariant *av = g_variant_lookup_value(dict,
						"xesam:artist", G_VARIANT_TYPE("as"));
					if (av) {
						if (g_variant_n_children(av) > 0) {
							GVariant *first = g_variant_get_child_value(av, 0);
							if (first && g_variant_is_of_type(first,
									G_VARIANT_TYPE_STRING)) {
								g_strlcpy(t->artist,
									g_variant_get_string(first, NULL),
									sizeof(t->artist));
							}
							if (first) g_variant_unref(first);
						}
						g_variant_unref(av);
					}
					GVariant *iv = g_variant_lookup_value(dict,
						"mpris:trackid", G_VARIANT_TYPE_OBJECT_PATH);
					if (iv) {
						g_strlcpy(t->id, g_variant_get_string(iv, NULL),
							sizeof(t->id));
						g_variant_unref(iv);
					}
					g_ptr_array_add(result->tracks, t);
					g_variant_unref(dict);
				}
				g_variant_unref(arr);
				g_variant_unref(meta);
			} else if (err) {
				g_clear_error(&err);
			}
		}
		if (paths) g_free(paths);
		if (tracks_v) g_variant_unref(tracks_v);
		if (res) g_variant_unref(res);
		/* Drop tracks that already played, keeping what comes after current. */
		GVariant *mr = g_dbus_connection_call_sync(conn, bus,
			"/org/mpris/MediaPlayer2", "org.freedesktop.DBus.Properties", "Get",
			g_variant_new("(ss)", "org.mpris.MediaPlayer2.Player", "Metadata"),
			G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 1000, cancellable, &err);
		if (mr) {
			GVariant *mv = NULL;
			g_variant_get(mr, "(v)", &mv);
			char current[160] = {0};
			if (mv && g_variant_is_of_type(mv, G_VARIANT_TYPE("a{sv}"))) {
				GVariant *idv = g_variant_lookup_value(mv, "mpris:trackid",
					G_VARIANT_TYPE_OBJECT_PATH);
				if (idv) {
					g_strlcpy(current, g_variant_get_string(idv, NULL),
						sizeof(current));
					g_variant_unref(idv);
				}
			}
			if (mv) g_variant_unref(mv);
			g_variant_unref(mr);
			if (current[0]) {
				for (guint i = 0; i < result->tracks->len; i++) {
					struct queue_track *t = g_ptr_array_index(result->tracks, i);
					if (strcmp(t->id, current) == 0) {
						for (guint k = 0; k <= i; k++) {
							g_ptr_array_remove_index(result->tracks, 0);
						}
						break;
					}
				}
			}
		} else if (err) {
			g_clear_error(&err);
		}
	}
	g_free(bus);
	g_object_unref(conn);
	g_task_return_pointer(task, result, queue_result_free);
}

static void on_queue_fetch_ready(GObject *source, GAsyncResult *res, gpointer user_data) {
	(void)source;
	struct bar_app *app = user_data;
	app->queue_busy = false;
	struct queue_result *r = g_task_propagate_pointer(G_TASK(res), NULL);
	if (!r) {
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		return;
	}
	if (app->queue_tracks) g_ptr_array_unref(app->queue_tracks);
	app->queue_tracks = r->tracks ? r->tracks : g_ptr_array_new_with_free_func(g_free);
	r->tracks = NULL;
	app->queue_supported = r->supported;
	app->queue_loaded = true;
	queue_result_free(r);
	app->queue_last_poll_us = g_get_monotonic_time();
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void queue_refresh(struct bar_app *app, bool force) {
	if (!app || app->queue_busy) return;
	gint64 now = g_get_monotonic_time();
	if (!force && app->queue_last_poll_us > 0 &&
			(now - app->queue_last_poll_us) < 5 * G_USEC_PER_SEC) {
		return;
	}
	if (!app->media_player_name[0]) {
		if (app->queue_tracks) g_ptr_array_unref(app->queue_tracks);
		app->queue_tracks = g_ptr_array_new_with_free_func(g_free);
		app->queue_supported = false;
		app->queue_loaded = true;
		app->queue_last_poll_us = now;
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
		return;
	}
	struct queue_job *job = g_new0(struct queue_job, 1);
	g_strlcpy(job->player, app->media_player_name, sizeof(job->player));
	app->queue_busy = true;
	app->queue_last_poll_us = now;
	GTask *task = g_task_new(NULL, NULL, on_queue_fetch_ready, app);
	g_task_set_task_data(task, job, g_free);
	g_task_run_in_thread(task, queue_fetch_thread);
	g_object_unref(task);
}

/* --- Media tab panel switching (media / mixer / queue) --- */

static void media_modes_sync_buttons(struct bar_app *app) {
	if (!app) return;
	bool sh = strcmp(app->media_shuffle, "On") == 0;
	bool lp = strcmp(app->media_loop, "None") != 0;
	if (app->hub_shuffle_btn) {
		gtk_button_set_label(GTK_BUTTON(app->hub_shuffle_btn), sh ? "󰒝" : "󰒞");
		if (sh) gtk_widget_add_css_class(app->hub_shuffle_btn, "di-chip-active");
		else gtk_widget_remove_css_class(app->hub_shuffle_btn, "di-chip-active");
		gtk_widget_set_tooltip_text(app->hub_shuffle_btn,
			sh ? TR("随机播放：开", "Shuffle: on") : TR("随机播放：关", "Shuffle: off"));
	}
	if (app->hub_loop_btn) {
		gtk_button_set_label(GTK_BUTTON(app->hub_loop_btn),
			lp ? "󰑘" : "󰑖");
		if (lp) gtk_widget_add_css_class(app->hub_loop_btn, "di-chip-active");
		else gtk_widget_remove_css_class(app->hub_loop_btn, "di-chip-active");
		const char *tip = strcmp(app->media_loop, "Track") == 0
			? TR("循环：单曲", "Loop: track")
			: (strcmp(app->media_loop, "Playlist") == 0
				? TR("循环：列表", "Loop: playlist")
				: TR("循环：关", "Loop: off"));
		gtk_widget_set_tooltip_text(app->hub_loop_btn, tip);
	}
	if (app->hub_play_btn) {
		gtk_button_set_label(GTK_BUTTON(app->hub_play_btn),
			app->media_playing ? "󰏤" : "󰐊");
	}
}

static void on_shuffle_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	bool on = strcmp(app->media_shuffle, "On") != 0;
	g_strlcpy(app->media_shuffle, on ? "On" : "Off", sizeof(app->media_shuffle));
	media_modes_sync_buttons(app);
	if (app->media_player_name[0]) {
		const char *const argv[] = {
			"playerctl", "-p", app->media_player_name, "shuffle", "Toggle", NULL
		};
		run_fire_and_forget(argv);
	} else {
		const char *const argv[] = {"playerctl", "shuffle", "Toggle", NULL};
		run_fire_and_forget(argv);
	}
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void on_loop_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	const char *next = "None";
	if (strcmp(app->media_loop, "None") == 0) next = "Playlist";
	else if (strcmp(app->media_loop, "Playlist") == 0) next = "Track";
	else next = "None";
	g_strlcpy(app->media_loop, next, sizeof(app->media_loop));
	media_modes_sync_buttons(app);
	if (app->media_player_name[0]) {
		const char *const argv[] = {
			"playerctl", "-p", app->media_player_name, "loop", next, NULL
		};
		run_fire_and_forget(argv);
	} else {
		const char *const argv[] = {"playerctl", "loop", next, NULL};
		run_fire_and_forget(argv);
	}
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void media_progress_geom(struct bar_app *app, double *tx, double *tw, double *py) {
	int w = app->hub_media_area ? gtk_widget_get_width(app->hub_media_area) : 0;
	(void)app;
	/* 780x324 reference geometry: margin 20, cover 168, gap 18, meter card
	 * 164 on the right. Seek lives in the 372px text column. */
	double meter_w = 164.0, gap = 18.0;
	*tx = 20.0 + 168.0 + gap;
	*tw = fmax(120.0, (double)w - *tx - meter_w - gap - 20.0);
	*py = 208.0;
}

static bool di_media_seek_press(struct bar_app *app, double x, double y) {
	if (!app || app->media_panel_mode != 0 || app->media_len_sec <= 1.0) return false;
	double tx = 0.0, tw = 0.0, py = 0.0;
	media_progress_geom(app, &tx, &tw, &py);
	if (y < py - 16.0 || y > py + 16.0) return false;
	if (x < tx - 6.0 || x > tx + tw + 6.0) return false;
	app->media_seek_drag = true;
	app->media_pos_sec = app->media_len_sec * clamp_d((x - tx) / tw, 0.0, 1.0);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
	return true;
}

static void di_media_seek_update(struct bar_app *app, double x) {
	if (!app || !app->media_seek_drag || app->media_len_sec <= 1.0) return;
	double tx = 0.0, tw = 0.0, py = 0.0;
	media_progress_geom(app, &tx, &tw, &py);
	(void)py;
	app->media_pos_sec = app->media_len_sec * clamp_d((x - tx) / tw, 0.0, 1.0);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void di_media_seek_release(struct bar_app *app, double x) {
	if (!app || !app->media_seek_drag) return;
	app->media_seek_drag = false;
	if (app->media_len_sec <= 1.0) return;
	double tx = 0.0, tw = 0.0, py = 0.0;
	media_progress_geom(app, &tx, &tw, &py);
	(void)py;
	app->media_pos_sec = app->media_len_sec * clamp_d((x - tx) / tw, 0.0, 1.0);
	char posbuf[32];
	snprintf(posbuf, sizeof(posbuf), "%.3f", app->media_pos_sec);
	if (app->media_player_name[0]) {
		const char *const argv[] = {
			"playerctl", "-p", app->media_player_name, "position", posbuf, NULL
		};
		run_fire_and_forget(argv);
	} else {
		const char *const argv[] = {"playerctl", "position", posbuf, NULL};
		run_fire_and_forget(argv);
	}
	app->media_act_grace_us = g_get_monotonic_time() + 1200000LL;
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void hub_media_panel_sync(struct bar_app *app) {
	if (!app) return;
	if (app->hub_media_ctrls) {
		gtk_widget_set_visible(app->hub_media_ctrls, app->media_panel_mode == 0);
	}
	if (app->hub_mixer_btn) {
		if (app->media_panel_mode == 1) {
			gtk_widget_add_css_class(app->hub_mixer_btn, "ref-chip-active");
		} else {
			gtk_widget_remove_css_class(app->hub_mixer_btn, "ref-chip-active");
		}
	}
	if (app->hub_queue_btn) {
		if (app->media_panel_mode == 2) {
			gtk_widget_add_css_class(app->hub_queue_btn, "ref-chip-active");
		} else {
			gtk_widget_remove_css_class(app->hub_queue_btn, "ref-chip-active");
		}
	}
}

static void on_hub_mixer_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	app->media_panel_mode = (app->media_panel_mode == 1) ? 0 : 1;
	if (app->media_panel_mode == 1) app_mixer_poll(app);
	hub_apply_view(app, app->hub_active_tab);
}

static void on_hub_queue_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	app->media_panel_mode = (app->media_panel_mode == 2) ? 0 : 2;
	if (app->media_panel_mode == 2) queue_refresh(app, true);
	hub_apply_view(app, app->hub_active_tab);
}

static gboolean on_status_tick(gpointer user_data) {
	struct bar_app *app = user_data;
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
	/* Advance Dynamic Island Time Tools (Timer / Stopwatch / Focus / Alarm) */
	{
		gint64 now_us = g_get_monotonic_time();
		double tdt = (app->di_last_time_tick_us > 0)
			? clamp_d((double)(now_us - app->di_last_time_tick_us) * 1e-6, 0.0, 2.5)
			: 1.0;
		app->di_last_time_tick_us = now_us;
		bool alert_just_fired = false;
		if (app->di_timer_running && app->di_timer_rem_sec > 0.0) {
			app->di_timer_rem_sec -= tdt;
			if (app->di_timer_rem_sec <= 0.0) {
				app->di_timer_rem_sec = 0.0;
				app->di_timer_running = false;
				app->di_timer_alert = true;
				alert_just_fired = true;
				const char *const ch_argv[] = {"paplay", "/usr/share/sounds/freedesktop/stereo/alarm-clock-elapsed.oga", NULL};
				run_fire_and_forget(ch_argv);
			}
		}
		if (app->di_focus_running && app->di_focus_rem_sec > 0.0) {
			app->di_focus_rem_sec -= tdt;
			if (app->di_focus_rem_sec <= 0.0) {
				app->di_focus_rem_sec = 0.0;
				app->di_focus_running = false;
				app->di_timer_alert = true;
				alert_just_fired = true;
				const char *const ch_argv[] = {"paplay", "/usr/share/sounds/freedesktop/stereo/complete.oga", NULL};
				run_fire_and_forget(ch_argv);
			}
		}
		if (app->di_sw_running) {
			app->di_sw_elapsed_sec += tdt;
		}
		if (app->di_alarm_enabled && tm_now.tm_hour == app->di_alarm_hour && tm_now.tm_min == app->di_alarm_min) {
			int day_min = tm_now.tm_hour * 60 + tm_now.tm_min;
			if (app->di_alarm_last_fired_min != day_min) {
				app->di_alarm_last_fired_min = day_min;
				app->di_timer_alert = true;
				alert_just_fired = true;
				const char *const ch_argv[] = {"paplay", "/usr/share/sounds/freedesktop/stereo/alarm-clock-elapsed.oga", NULL};
				run_fire_and_forget(ch_argv);
			}
		}
		if (alert_just_fired && app->bar_style == 1 && app->island_minimal_mode &&
				(app->island_phase == ANIM_HIDDEN || app->island_phase == ANIM_CLOSING)) {
			show_island(app, ISLAND_PILL_PREVIEW, GTK_WIDGET(app->notch_btn));
		}
		if (app->pill_preview_area && app->island_page == ISLAND_PILL_PREVIEW) {
			gtk_widget_queue_draw(app->pill_preview_area);
		}
		/* Trigger per-digit vertical roll when HHMMSS changes */
		char hms[16];
		snprintf(hms, sizeof(hms), "%02d%02d%02d", tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec);
		if (app->di_clk_curr[0] == '\0') {
			memcpy(app->di_clk_prev, hms, 7);
			memcpy(app->di_clk_curr, hms, 7);
			for (int i = 0; i < 6; i++) app->di_clk_roll[i] = 1.0;
		} else {
			for (int i = 0; i < 6; i++) {
				if (app->di_clk_curr[i] != hms[i]) {
					app->di_clk_prev[i] = app->di_clk_curr[i];
					app->di_clk_curr[i] = hms[i];
					app->di_clk_roll[i] = 0.0;
				}
			}
		}
	}
	if (app->notch_lbl) {
		char nb[32];
		strftime(nb, sizeof(nb), "%H:%M", &tm_now);
		gtk_label_set_text(GTK_LABEL(app->notch_lbl), nb);
	}
	if (app->notch_pill_area) {
		gtk_widget_queue_draw(app->notch_pill_area);
	}
	if (app->hub_time_area && app->island_page == ISLAND_SINGLE_HUB && app->hub_active_tab == 2) {
		gtk_widget_queue_draw(app->hub_time_area);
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
		if (app->bar_style == 1) poll_privacy_activity(app);
		if (app->island_page == ISLAND_SINGLE_HUB && app->media_panel_mode == 1) {
			app_mixer_poll(app);
		}
		if (app->island_page == ISLAND_SINGLE_HUB && app->media_panel_mode == 2) {
			queue_refresh(app, false);
		}
		if (app->island_page == ISLAND_CLOCK || app->island_page == ISLAND_SINGLE_HUB ||
				app->draw_open || (app->widgets && app->widgets->len > 0)) {
			poll_sys_telemetry(app);
			poll_ext_telemetry(app);
		}
	}
	if (tick_count % 60 == 0) {
		fetch_weather_async(app, false);
	}
	notifications_tick(app);
	device_events_tick(app);
	call_tick(app);
	tick_count++;
	return G_SOURCE_CONTINUE;
}

/* --- IPC --- */

static void toggle_draw_pad(struct bar_app *app);

static void sync_bar_glass_blur(struct bar_app *app);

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
	} else if (strcmp(line, "TOGGLE_HOTKEYS") == 0) {
		extern void toggle_hotkeys_modal(struct bar_app *app);
		toggle_hotkeys_modal(app);
	} else if (strncmp(line, "DESKTOP_MENU ", 13) == 0) {
		/* Right-click desktop menu disabled; display settings moved into Settings panel */
		(void)0;
	} else if (strncmp(line, "THEME_SEED ", 11) == 0) {
		/* Monochrome shell: ignore wallpaper-derived seeds so the UI stays
		 * greyscale the way the reference dynamic island is. */
		(void)line;
	} else if (strncmp(line, "OUT_INFO ", 9) == 0) {
		char oname[64] = {0};
		int w = 0, h = 0, mhz = 0;
		if (sscanf(line + 9, "%63s %d %d %d", oname, &w, &h, &mhz) >= 4) {
			snprintf(app->out_name, sizeof(app->out_name), "%s", oname);
			app->out_w = w;
			if (app->bar_glass) sync_bar_glass_blur(app);
			app->out_h = h;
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
	} else if (strncmp(line, "FULLSCREEN ", 11) == 0) {
		bool fs = atoi(line + 11) != 0;
		if (app->island_fs_hidden != fs) {
			app->island_fs_hidden = fs;
			if (fs) {
				if (app->island_leave_timeout) {
					g_source_remove(app->island_leave_timeout);
					app->island_leave_timeout = 0;
				}
				if (app->island_phase != ANIM_HIDDEN) hide_island(app);
				if (app->notch_wrap) gtk_widget_set_visible(app->notch_wrap, FALSE);
			} else {
				if (app->bar_style == 1 && app->notch_wrap) {
					gtk_widget_set_visible(app->notch_wrap, TRUE);
				}
				if (app->notch_btn) gtk_widget_set_opacity(app->notch_btn, 1.0);
				if (app->notifications && app->notifications->len > 0) {
					notif_show_newest(app);
				}
			}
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
			if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
			if (app->pill_preview_area) gtk_widget_queue_draw(app->pill_preview_area);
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
	island_entry_watch_focus(app, app->wp_search_entry);

	GtkWidget *home_btn = gtk_button_new_with_label("󰋜");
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
	island_entry_watch_focus(app, app->search_entry);
	gtk_box_append(GTK_BOX(search_wrap), search_ico);
	gtk_box_append(GTK_BOX(search_wrap), app->search_entry);

	GtkWidget *cat_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	const char *cat_labels[4] = {
		TR("⊞ 全部", "⊞ All"),
		TR(">_ 开发", ">_ Dev"),
		TR("◎ 影音", "◎ Media"),
		TR("󰒓 工具", "󰒓 Tools")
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

/* --------------------------------------------------------------------------
 * Shared reference-style panel primitives (Settings + Wi-Fi / Bluetooth)
 * -------------------------------------------------------------------------- */
static GtkWidget *ref_icon_tile(const char *glyph, const char *tile_css, int size) {
	GtkWidget *tile = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(tile, tile_css ? tile_css : "stg-row-icon");
	gtk_widget_set_size_request(tile, size, size);
	gtk_widget_set_hexpand(tile, FALSE);
	gtk_widget_set_halign(tile, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(tile, GTK_ALIGN_CENTER);
	GtkWidget *ico = gtk_label_new(glyph);
	gtk_widget_set_hexpand(ico, TRUE);
	gtk_widget_set_halign(ico, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(tile), ico);
	return tile;
}

static GtkWidget *ref_ellipsized_label(const char *text, const char *css, float xalign) {
	GtkWidget *lbl = gtk_label_new(text ? text : "");
	gtk_widget_add_css_class(lbl, css);
	gtk_widget_set_halign(lbl, GTK_ALIGN_START);
	gtk_label_set_xalign(GTK_LABEL(lbl), xalign);
	gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
	return lbl;
}

static GtkWidget *stg_row_content(const char *icon, const char *title,
		const char *detail, GtkWidget *ctrl, GtkWidget **out_detail) {
	GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
	gtk_widget_set_hexpand(inner, TRUE);
	gtk_widget_set_margin_start(inner, 14);
	gtk_widget_set_margin_end(inner, 14);
	gtk_widget_set_margin_top(inner, 12);
	gtk_widget_set_margin_bottom(inner, 12);

	if (icon && icon[0]) {
		gtk_box_append(GTK_BOX(inner), ref_icon_tile(icon, "stg-row-icon", 36));
	}

	GtkWidget *texts = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(texts, TRUE);
	gtk_widget_set_valign(texts, GTK_ALIGN_CENTER);
	GtkWidget *t = ref_ellipsized_label(title, "stg-row-title", 0.0f);
	gtk_label_set_wrap(GTK_LABEL(t), FALSE);
	gtk_box_append(GTK_BOX(texts), t);
	if (detail && detail[0]) {
		GtkWidget *d = ref_ellipsized_label(detail, "stg-row-detail", 0.0f);
		gtk_label_set_wrap(GTK_LABEL(d), FALSE);
		gtk_widget_set_tooltip_text(d, detail);
		gtk_box_append(GTK_BOX(texts), d);
		if (out_detail) *out_detail = d;
	}
	gtk_box_append(GTK_BOX(inner), texts);

	if (ctrl) {
		gtk_widget_set_valign(ctrl, GTK_ALIGN_CENTER);
		gtk_box_append(GTK_BOX(inner), ctrl);
	}
	return inner;
}

static GtkWidget *stg_make_row(const char *icon, const char *title,
		const char *detail, GtkWidget *ctrl) {
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(row, "stg-row");
	gtk_widget_set_hexpand(row, TRUE);
	gtk_box_append(GTK_BOX(row), stg_row_content(icon, title, detail, ctrl, NULL));
	return row;
}

static GtkWidget *stg_make_row_ex(const char *icon, const char *title,
		const char *detail, GtkWidget *ctrl, GtkWidget **out_detail) {
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(row, "stg-row");
	gtk_widget_set_hexpand(row, TRUE);
	gtk_box_append(GTK_BOX(row),
		stg_row_content(icon, title, detail, ctrl, out_detail));
	return row;
}

static GtkWidget *stg_make_link_row(const char *icon, const char *title,
		const char *detail, GCallback cb, gpointer data) {
	GtkWidget *btn = gtk_button_new();
	gtk_widget_add_css_class(btn, "stg-row");
	gtk_widget_set_focus_on_click(btn, FALSE);
	gtk_widget_set_cursor_from_name(btn, "pointer");
	GtkWidget *inner = stg_row_content(icon, title, detail, NULL, NULL);
	GtkWidget *chev = gtk_label_new("󰅂");
	gtk_widget_add_css_class(chev, "stg-chevron");
	gtk_widget_set_valign(chev, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(inner), chev);
	gtk_button_set_child(GTK_BUTTON(btn), inner);
	g_signal_connect(btn, "clicked", cb, data);
	return btn;
}

static void about_v100_trigger_sweep(struct bar_app *app);
static void on_about_v100_badge_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data);
static void on_about_v100_badge_enter(GtkEventControllerMotion *ctrl, double x, double y, gpointer data);
static void on_about_v100_badge_pressed(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data);

static GtkWidget *stg_group_new(const char *label, const char *note) {
	GtkWidget *group = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_hexpand(group, TRUE);
	GtkWidget *lbl = gtk_label_new(label);
	gtk_widget_add_css_class(lbl, "stg-group-label");
	gtk_widget_set_halign(lbl, GTK_ALIGN_START);
	gtk_widget_set_margin_start(lbl, 2);
	gtk_widget_set_margin_top(lbl, 4);
	gtk_box_append(GTK_BOX(group), lbl);
	if (note && note[0]) {
		GtkWidget *n = gtk_label_new(note);
		gtk_widget_add_css_class(n, "stg-group-note");
		gtk_widget_set_halign(n, GTK_ALIGN_START);
		gtk_widget_set_hexpand(n, TRUE);
		gtk_label_set_wrap(GTK_LABEL(n), TRUE);
		gtk_label_set_wrap_mode(GTK_LABEL(n), PANGO_WRAP_WORD_CHAR);
		gtk_widget_set_margin_start(n, 2);
		gtk_widget_set_margin_bottom(n, 2);
		gtk_box_append(GTK_BOX(group), n);
	}
	return group;
}

static GtkWidget *stg_scroll_page_new(GtkWidget **out_content) {
	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_widget_add_css_class(scroll, "stg-scroll");
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_hexpand(scroll, TRUE);
	gtk_widget_set_vexpand(scroll, TRUE);
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_margin_start(page, 20);
	gtk_widget_set_margin_end(page, 18);
	gtk_widget_set_margin_top(page, 12);
	gtk_widget_set_margin_bottom(page, 14);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), page);
	if (out_content) *out_content = page;
	return scroll;
}

static GtkWidget *stg_make_switch(bool active, GCallback cb, gpointer data) {
	GtkWidget *sw = gtk_switch_new();
	gtk_widget_add_css_class(sw, "stg-switch");
	gtk_switch_set_active(GTK_SWITCH(sw), active);
	gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);
	if (cb) g_signal_connect(sw, "state-set", cb, data);
	return sw;
}

static GtkWidget *stg_make_seg(const char *const *labels, int n, int active,
		GCallback cb, gpointer data) {
	GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_widget_add_css_class(wrap, "stg-seg-wrap");
	gtk_widget_set_halign(wrap, GTK_ALIGN_END);
	gtk_widget_set_valign(wrap, GTK_ALIGN_CENTER);
	for (int i = 0; i < n; i++) {
		GtkWidget *b = gtk_button_new_with_label(labels[i]);
		gtk_widget_add_css_class(b, "stg-seg");
		if (i == active) gtk_widget_add_css_class(b, "stg-seg-active");
		gtk_widget_set_focus_on_click(b, FALSE);
		gtk_widget_set_cursor_from_name(b, "pointer");
		g_object_set_data(G_OBJECT(b), "seg-index", GINT_TO_POINTER(i));
		g_signal_connect(b, "clicked", cb, data);
		gtk_box_append(GTK_BOX(wrap), b);
	}
	return wrap;
}

static void stg_seg_set_active(GtkButton *btn) {
	GtkWidget *par = gtk_widget_get_parent(GTK_WIDGET(btn));
	if (!par) return;
	for (GtkWidget *c = gtk_widget_get_first_child(par); c;
			c = gtk_widget_get_next_sibling(c)) {
		if (!GTK_IS_BUTTON(c)) continue;
		if (c == GTK_WIDGET(btn)) gtk_widget_add_css_class(c, "stg-seg-active");
		else gtk_widget_remove_css_class(c, "stg-seg-active");
	}
}

static GtkWidget *conn_make_empty(const char *icon, const char *title, const char *detail) {
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 7);
	gtk_widget_add_css_class(box, "conn-empty");
	gtk_widget_set_hexpand(box, TRUE);
	gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
	GtkWidget *ico = gtk_label_new(icon);
	gtk_widget_add_css_class(ico, "conn-empty-icon");
	gtk_widget_set_halign(ico, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(box), ico);
	GtkWidget *t = gtk_label_new(title);
	gtk_widget_add_css_class(t, "conn-empty-title");
	gtk_widget_set_halign(t, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(box), t);
	if (detail && detail[0]) {
		GtkWidget *d = gtk_label_new(detail);
		gtk_widget_add_css_class(d, "conn-empty-detail");
		gtk_widget_set_halign(d, GTK_ALIGN_CENTER);
		gtk_label_set_justify(GTK_LABEL(d), GTK_JUSTIFY_CENTER);
		gtk_label_set_wrap(GTK_LABEL(d), TRUE);
		gtk_label_set_wrap_mode(GTK_LABEL(d), PANGO_WRAP_WORD_CHAR);
		gtk_label_set_max_width_chars(GTK_LABEL(d), 48);
		gtk_box_append(GTK_BOX(box), d);
	}
	return box;
}


static void on_panel_close_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (app) hide_island(app);
}

static void on_modal_scrim_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h,
		gpointer data) {
	(void)area;
	(void)data;
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.62);
	cairo_rectangle(cr, 0.0, 0.0, (double)w, (double)h);
	cairo_fill(cr);
}

static void on_wifi_modal_scrim_pressed(GtkGestureClick *gesture, int n_press,
		double x, double y, gpointer data) {
	(void)gesture; (void)n_press; (void)x; (void)y;
	struct bar_app *app = data;
	if (!app) return;
	hide_wifi_pw_panel(app);
	set_wifi_status_msg(app, "");
}

static GtkWidget *conn_make_badge(const char *text) {
	GtkWidget *badge = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(badge, "conn-net-badge");
	gtk_widget_set_valign(badge, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(badge), gtk_label_new(text));
	return badge;
}

static GtkWidget *build_connect_page(struct bar_app *app) {
	GtkWidget *overlay = gtk_overlay_new();
	gtk_widget_set_hexpand(overlay, TRUE);
	gtk_widget_set_vexpand(overlay, TRUE);

	GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_add_css_class(root, "stg-root");
	gtk_widget_set_hexpand(root, TRUE);
	gtk_widget_set_vexpand(root, TRUE);
	gtk_widget_set_margin_top(root, 14);

	/* Header: title + Wi-Fi/Bluetooth tabs + close. */
	GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_set_margin_start(header, 20);
	gtk_widget_set_margin_end(header, 20);
	gtk_widget_set_valign(header, GTK_ALIGN_CENTER);
	GtkWidget *titles = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(titles, TRUE);
	GtkWidget *title = gtk_label_new(TR("连接", "Connections"));
	gtk_widget_add_css_class(title, "stg-title");
	gtk_widget_set_halign(title, GTK_ALIGN_START);
	GtkWidget *sub = gtk_label_new(TR("Wi-Fi 与蓝牙网络", "Wi-Fi and Bluetooth"));
	gtk_widget_add_css_class(sub, "stg-subtitle");
	gtk_widget_set_halign(sub, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(titles), title);
	gtk_box_append(GTK_BOX(titles), sub);

	GtkWidget *tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_widget_add_css_class(tabs, "conn-tabs");
	gtk_widget_set_valign(tabs, GTK_ALIGN_CENTER);
	app->conn_seg_wifi = gtk_button_new_with_label("Wi-Fi");
	app->conn_seg_bt = gtk_button_new_with_label(TR("蓝牙", "Bluetooth"));
	gtk_widget_add_css_class(app->conn_seg_wifi, "conn-tab");
	gtk_widget_add_css_class(app->conn_seg_wifi, "conn-tab-active");
	gtk_widget_add_css_class(app->conn_seg_bt, "conn-tab");
	gtk_widget_set_focus_on_click(app->conn_seg_wifi, FALSE);
	gtk_widget_set_focus_on_click(app->conn_seg_bt, FALSE);
	gtk_widget_set_cursor_from_name(app->conn_seg_wifi, "pointer");
	gtk_widget_set_cursor_from_name(app->conn_seg_bt, "pointer");
	g_signal_connect(app->conn_seg_wifi, "clicked",
		G_CALLBACK(on_conn_seg_wifi_clicked), app);
	g_signal_connect(app->conn_seg_bt, "clicked",
		G_CALLBACK(on_conn_seg_bt_clicked), app);
	gtk_box_append(GTK_BOX(tabs), app->conn_seg_wifi);
	gtk_box_append(GTK_BOX(tabs), app->conn_seg_bt);

	GtkWidget *close_btn = gtk_button_new_with_label("󰅖");
	gtk_widget_add_css_class(close_btn, "stg-close");
	gtk_widget_set_tooltip_text(close_btn, TR("关闭", "Close"));
	gtk_widget_set_valign(close_btn, GTK_ALIGN_CENTER);
	gtk_widget_set_focus_on_click(close_btn, FALSE);
	g_signal_connect(close_btn, "clicked", G_CALLBACK(on_panel_close_clicked), app);

	gtk_box_append(GTK_BOX(header), titles);
	gtk_box_append(GTK_BOX(header), tabs);
	gtk_box_append(GTK_BOX(header), close_btn);
	gtk_box_append(GTK_BOX(root), header);

	app->conn_sub_stack = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(app->conn_sub_stack),
		GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(app->conn_sub_stack), 270);
	gtk_widget_set_hexpand(app->conn_sub_stack, TRUE);
	gtk_widget_set_vexpand(app->conn_sub_stack, TRUE);

	/* ------------------------------------------------------------ Wi-Fi page */
	GtkWidget *wifi_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_hexpand(wifi_page, TRUE);
	gtk_widget_set_margin_start(wifi_page, 20);
	gtk_widget_set_margin_end(wifi_page, 20);
	gtk_widget_set_margin_bottom(wifi_page, 12);

	GtkWidget *wifi_ctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_valign(wifi_ctrl, GTK_ALIGN_CENTER);
	app->net_wifi_scan_btn = gtk_button_new_with_label("↻");
	gtk_widget_add_css_class(app->net_wifi_scan_btn, "conn-icon-btn");
	gtk_widget_set_tooltip_text(app->net_wifi_scan_btn, TR("重新扫描", "Rescan networks"));
	gtk_widget_set_focus_on_click(app->net_wifi_scan_btn, FALSE);
	gtk_widget_set_cursor_from_name(app->net_wifi_scan_btn, "pointer");
	g_signal_connect(app->net_wifi_scan_btn, "clicked",
		G_CALLBACK(on_wifi_rescan_clicked), app);
	app->net_wifi_sw = gtk_switch_new();
	gtk_widget_add_css_class(app->net_wifi_sw, "stg-switch");
	gtk_widget_set_valign(app->net_wifi_sw, GTK_ALIGN_CENTER);
	g_signal_connect(app->net_wifi_sw, "notify::active",
		G_CALLBACK(on_wifi_switch_toggled), app);
	gtk_box_append(GTK_BOX(wifi_ctrl), app->net_wifi_scan_btn);
	gtk_box_append(GTK_BOX(wifi_ctrl), app->net_wifi_sw);

	app->net_wifi_detail_lbl = NULL;
	GtkWidget *wifi_hero = stg_make_row_ex("󰤨", "Wi-Fi",
		TR("正在读取状态…", "Reading status…"), wifi_ctrl,
		&app->net_wifi_detail_lbl);
	gtk_box_append(GTK_BOX(wifi_page), wifi_hero);

	/* Wired connection summary — the Wi-Fi page still acknowledges the active
	 * Ethernet link, which is how most desktops (including this one) are up. */
	app->net_eth_section = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_visible(app->net_eth_section, FALSE);
	GtkWidget *eth_group = stg_group_new(TR("当前连接", "Current connection"), NULL);
	app->net_eth_detail = NULL;
	GtkWidget *eth_row = stg_make_row_ex("󰈀", TR("有线网络", "Wired network"),
		TR("正在读取…", "Reading…"), conn_make_badge(TR("已连接", "Connected")),
		&app->net_eth_detail);
	gtk_box_append(GTK_BOX(eth_group), eth_row);
	gtk_box_append(GTK_BOX(app->net_eth_section), eth_group);
	gtk_box_append(GTK_BOX(wifi_page), app->net_eth_section);

	/* Available networks heading + transient status line. */
	GtkWidget *avail_head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_margin_top(avail_head, 4);
	app->net_wifi_count_lbl = gtk_label_new(TR("可用网络", "Available networks"));
	gtk_widget_add_css_class(app->net_wifi_count_lbl, "stg-group-label");
	gtk_widget_set_halign(app->net_wifi_count_lbl, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(avail_head), app->net_wifi_count_lbl);
	gtk_box_append(GTK_BOX(wifi_page), avail_head);

	app->net_wifi_status_lbl = gtk_label_new("");
	gtk_widget_add_css_class(app->net_wifi_status_lbl, "conn-status");
	gtk_widget_set_halign(app->net_wifi_status_lbl, GTK_ALIGN_START);
	gtk_widget_set_hexpand(app->net_wifi_status_lbl, TRUE);
	gtk_label_set_wrap(GTK_LABEL(app->net_wifi_status_lbl), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(app->net_wifi_status_lbl), PANGO_WRAP_WORD_CHAR);
	gtk_widget_set_visible(app->net_wifi_status_lbl, FALSE);
	gtk_box_append(GTK_BOX(wifi_page), app->net_wifi_status_lbl);

	app->net_wifi_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_hexpand(app->net_wifi_list, TRUE);
	gtk_box_append(GTK_BOX(wifi_page), app->net_wifi_list);
	GtkWidget *wscroll = gtk_scrolled_window_new();
	gtk_widget_add_css_class(wscroll, "stg-scroll");
	gtk_widget_add_css_class(wscroll, "conn-edge-scroll");
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(wscroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(wscroll), FALSE);
	gtk_widget_set_hexpand(wscroll, TRUE);
	gtk_widget_set_vexpand(wscroll, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(wscroll), wifi_page);
	gtk_stack_add_named(GTK_STACK(app->conn_sub_stack), wscroll, "wifi");

	/* --------------------------------------------------------- Bluetooth page */
	GtkWidget *bt_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_set_hexpand(bt_page, TRUE);
	gtk_widget_set_margin_start(bt_page, 20);
	gtk_widget_set_margin_end(bt_page, 20);
	gtk_widget_set_margin_bottom(bt_page, 12);

	GtkWidget *bt_ctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_valign(bt_ctrl, GTK_ALIGN_CENTER);
	GtkWidget *bt_scan = gtk_button_new_with_label("↻");
	gtk_widget_add_css_class(bt_scan, "conn-icon-btn");
	gtk_widget_set_tooltip_text(bt_scan, TR("扫描附近蓝牙设备", "Scan for devices"));
	gtk_widget_set_focus_on_click(bt_scan, FALSE);
	gtk_widget_set_cursor_from_name(bt_scan, "pointer");
	g_signal_connect(bt_scan, "clicked", G_CALLBACK(on_bt_scan_clicked), app);
	app->bt_sw = gtk_switch_new();
	gtk_widget_add_css_class(app->bt_sw, "stg-switch");
	gtk_widget_set_valign(app->bt_sw, GTK_ALIGN_CENTER);
	g_signal_connect(app->bt_sw, "notify::active",
		G_CALLBACK(on_bt_switch_toggled), app);
	gtk_box_append(GTK_BOX(bt_ctrl), bt_scan);
	gtk_box_append(GTK_BOX(bt_ctrl), app->bt_sw);

	app->bt_detail_lbl = NULL;
	GtkWidget *bt_hero = stg_make_row_ex("󰂯", TR("蓝牙", "Bluetooth"),
		TR("正在读取状态…", "Reading status…"), bt_ctrl, &app->bt_detail_lbl);
	gtk_box_append(GTK_BOX(bt_page), bt_hero);

	GtkWidget *bt_head = gtk_label_new(TR("附近设备", "Nearby devices"));
	gtk_widget_add_css_class(bt_head, "stg-group-label");
	gtk_widget_set_halign(bt_head, GTK_ALIGN_START);
	gtk_widget_set_margin_top(bt_head, 4);
	gtk_box_append(GTK_BOX(bt_page), bt_head);

	app->bt_status_lbl = gtk_label_new("");
	gtk_widget_add_css_class(app->bt_status_lbl, "conn-status");
	gtk_widget_set_halign(app->bt_status_lbl, GTK_ALIGN_START);
	gtk_widget_set_hexpand(app->bt_status_lbl, TRUE);
	gtk_label_set_wrap(GTK_LABEL(app->bt_status_lbl), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(app->bt_status_lbl), PANGO_WRAP_WORD_CHAR);
	gtk_widget_set_visible(app->bt_status_lbl, FALSE);
	gtk_box_append(GTK_BOX(bt_page), app->bt_status_lbl);

	app->bt_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_hexpand(app->bt_list, TRUE);
	gtk_box_append(GTK_BOX(bt_page), app->bt_list);
	GtkWidget *bscroll = gtk_scrolled_window_new();
	gtk_widget_add_css_class(bscroll, "stg-scroll");
	gtk_widget_add_css_class(bscroll, "conn-edge-scroll");
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(bscroll),
		GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(bscroll), FALSE);
	gtk_widget_set_hexpand(bscroll, TRUE);
	gtk_widget_set_vexpand(bscroll, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(bscroll), bt_page);
	gtk_stack_add_named(GTK_STACK(app->conn_sub_stack), bscroll, "bt");

	gtk_box_append(GTK_BOX(root), app->conn_sub_stack);
	gtk_overlay_set_child(GTK_OVERLAY(overlay), root);

	/* ---------------------------------------------------------- Password modal */
	app->net_wifi_pw_scrim = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->net_wifi_pw_scrim, TRUE);
	gtk_widget_set_vexpand(app->net_wifi_pw_scrim, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->net_wifi_pw_scrim),
		on_modal_scrim_draw, app, NULL);
	gtk_widget_set_visible(app->net_wifi_pw_scrim, FALSE);
	GtkGesture *scrim_click = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(scrim_click), GDK_BUTTON_PRIMARY);
	g_signal_connect(scrim_click, "pressed",
		G_CALLBACK(on_wifi_modal_scrim_pressed), app);
	gtk_widget_add_controller(app->net_wifi_pw_scrim,
		GTK_EVENT_CONTROLLER(scrim_click));
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), app->net_wifi_pw_scrim);

	app->net_wifi_pw_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_add_css_class(app->net_wifi_pw_box, "conn-modal-card");
	gtk_widget_set_size_request(app->net_wifi_pw_box, 380, -1);
	gtk_widget_set_halign(app->net_wifi_pw_box, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(app->net_wifi_pw_box, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(app->net_wifi_pw_box, FALSE);

	app->net_wifi_pw_title = gtk_label_new("");
	gtk_widget_add_css_class(app->net_wifi_pw_title, "conn-modal-title");
	gtk_widget_set_halign(app->net_wifi_pw_title, GTK_ALIGN_START);
	gtk_label_set_ellipsize(GTK_LABEL(app->net_wifi_pw_title), PANGO_ELLIPSIZE_END);
	GtkWidget *pw_sub = gtk_label_new(TR("输入 Wi-Fi 密码以连接", "Enter the Wi-Fi password to join"));
	gtk_widget_add_css_class(pw_sub, "conn-modal-sub");
	gtk_widget_set_halign(pw_sub, GTK_ALIGN_START);
	app->net_wifi_pw_msg = gtk_label_new("");
	gtk_widget_add_css_class(app->net_wifi_pw_msg, "conn-modal-msg");
	gtk_widget_set_halign(app->net_wifi_pw_msg, GTK_ALIGN_START);
	gtk_label_set_wrap(GTK_LABEL(app->net_wifi_pw_msg), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(app->net_wifi_pw_msg), PANGO_WRAP_WORD_CHAR);
	gtk_widget_set_visible(app->net_wifi_pw_msg, FALSE);

	app->net_wifi_pw_entry = gtk_entry_new();
	gtk_widget_add_css_class(app->net_wifi_pw_entry, "stg-entry");
	gtk_widget_set_hexpand(app->net_wifi_pw_entry, TRUE);
	gtk_entry_set_visibility(GTK_ENTRY(app->net_wifi_pw_entry), FALSE);
	gtk_entry_set_invisible_char(GTK_ENTRY(app->net_wifi_pw_entry), 0x2022);
	gtk_entry_set_placeholder_text(GTK_ENTRY(app->net_wifi_pw_entry),
		TR("输入 Wi-Fi 密码…", "Wi-Fi password…"));
	g_signal_connect(app->net_wifi_pw_entry, "activate",
		G_CALLBACK(on_wifi_pw_submit), app);
	island_entry_watch_focus(app, app->net_wifi_pw_entry);

	GtkWidget *pw_actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_halign(pw_actions, GTK_ALIGN_END);
	gtk_widget_set_margin_top(pw_actions, 4);
	GtkWidget *pw_cancel = gtk_button_new_with_label(TR("取消", "Cancel"));
	gtk_widget_add_css_class(pw_cancel, "conn-btn-ghost");
	gtk_widget_set_focus_on_click(pw_cancel, FALSE);
	gtk_widget_set_cursor_from_name(pw_cancel, "pointer");
	g_signal_connect(pw_cancel, "clicked", G_CALLBACK(on_wifi_pw_cancel), app);
	app->net_wifi_pw_btn = gtk_button_new_with_label(TR("连接", "Join"));
	gtk_widget_add_css_class(app->net_wifi_pw_btn, "conn-btn-primary");
	gtk_widget_set_focus_on_click(app->net_wifi_pw_btn, FALSE);
	gtk_widget_set_cursor_from_name(app->net_wifi_pw_btn, "pointer");
	g_signal_connect(app->net_wifi_pw_btn, "clicked",
		G_CALLBACK(on_wifi_pw_submit), app);
	gtk_box_append(GTK_BOX(pw_actions), pw_cancel);
	gtk_box_append(GTK_BOX(pw_actions), app->net_wifi_pw_btn);

	gtk_box_append(GTK_BOX(app->net_wifi_pw_box), app->net_wifi_pw_title);
	gtk_box_append(GTK_BOX(app->net_wifi_pw_box), pw_sub);
	gtk_box_append(GTK_BOX(app->net_wifi_pw_box), app->net_wifi_pw_msg);
	gtk_box_append(GTK_BOX(app->net_wifi_pw_box), app->net_wifi_pw_entry);
	gtk_box_append(GTK_BOX(app->net_wifi_pw_box), pw_actions);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), app->net_wifi_pw_box);

	return overlay;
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
		cairo_surface_t *cs = media_art_surface_get(app);
		if (cs) {
			double sw = (double)app->media_art_surf_w;
			double sh = (double)app->media_art_surf_h;
			double sc = fmax((cover_r * 2.0) / sw, (cover_r * 2.0) / sh);
			cairo_scale(cr, sc, sc);
			cairo_set_source_surface(cr, cs, -sw * 0.5, -sh * 0.5);
			cairo_paint(cr);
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
		vinyl_draw_text_ellipsized(cr, title_s, "Bricolage Grotesque Bold 15.0",
			text_x, pad + ch * 0.27, text_max_w,
			app->m3.on_surface[0], app->m3.on_surface[1], app->m3.on_surface[2], 0.96);
		vinyl_draw_text_ellipsized(cr, artist_s, "Bricolage Grotesque 10.5",
			text_x, pad + ch * 0.44, text_max_w,
			app->m3.on_surface_variant[0], app->m3.on_surface_variant[1], app->m3.on_surface_variant[2], 0.84);
	} else {
		vinyl_draw_text_ellipsized(cr, title_s, "Bricolage Grotesque Bold 15.0",
			text_x, pad + ch * 0.27, text_max_w, 0.98, 0.99, 1.0, 1.0);
		vinyl_draw_text_ellipsized(cr, artist_s, "Bricolage Grotesque 10.5",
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
	if (false) {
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
	PangoFontDescription *fd = pango_font_description_from_string("Bricolage Grotesque Bold 13");
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, mh_txt, -1);
	int mw = 0, mh = 0;
	pango_layout_get_pixel_size(pl, &mw, &mh);
	cairo_set_source_rgba(cr, m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.96);
	cairo_move_to(cr, pad_x, 8.0);
	pango_cairo_show_layout(cr, pl);

	pango_font_description_free(fd);
	fd = pango_font_description_from_string("Bricolage Grotesque 12");
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, yr_txt, -1);
	cairo_set_source_rgba(cr, m->on_surface_variant[0], m->on_surface_variant[1], m->on_surface_variant[2], 0.80);
	cairo_move_to(cr, pad_x + (double)mw + 2.0, 9.0);
	pango_cairo_show_layout(cr, pl);

	/* Weekday row */
	double cell_w = (left_w - pad_x) / 7.0;
	double wd_y = 40.0;
	pango_font_description_free(fd);
	fd = pango_font_description_from_string("Bricolage Grotesque 9.5");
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
		fd = pango_font_description_from_string(is_today ? "Bricolage Grotesque Bold 10" : "Bricolage Grotesque 10");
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
	fd = pango_font_description_from_string("Bricolage Grotesque Bold 13");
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
	fd = pango_font_description_from_string("Bricolage Grotesque Bold 46");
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
	fd = pango_font_description_from_string("Bricolage Grotesque 9.5");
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

/* ============================================================================
 * Reference card helpers: vector icons, close chip, notification placeholder
 * and the 2px countdown progress line. Everything is drawn with cairo / SVG
 * (no emoji or icon-font glyphs), so the cards stay crisp and grayscale.
 * ========================================================================== */

static void ref_svg_draw(cairo_t *cr, RsvgHandle *h, double x, double y,
		double w, double hgt, double r, double g, double b, double a) {
	if (!h || w <= 0.0 || hgt <= 0.0 || a <= 0.001) return;
	cairo_save(cr);
	cairo_translate(cr, x, y);
	cairo_push_group(cr);
	RsvgRectangle vp = { 0.0, 0.0, w, hgt };
	GError *err = NULL;
	bool ok = rsvg_handle_render_document(h, cr, &vp, &err);
	if (err) g_error_free(err);
	if (ok) {
		cairo_set_operator(cr, CAIRO_OPERATOR_IN);
		cairo_set_source_rgba(cr, r, g, b, a);
		cairo_paint(cr);
	}
	cairo_pop_group_to_source(cr);
	cairo_paint(cr);
	cairo_restore(cr);
}

static RsvgHandle *ref_svg_music(void) {
	static RsvgHandle *h = NULL;
	if (!h) {
		h = load_svg_mem_handle(
			"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
			"<path fill='#fff' d='M12 3v10.55c-.59-.34-1.27-.55-2-.55-2.21 0-4 1.79-4 4"
			"s1.79 4 4 4 4-1.79 4-4V7h4V3h-6z'/>"
			"</svg>");
	}
	return h;
}

static RsvgHandle *ref_svg_phone(bool incoming) {
	static RsvgHandle *h_plain = NULL;
	static RsvgHandle *h_incoming = NULL;
	RsvgHandle **slot = incoming ? &h_incoming : &h_plain;
	if (!*slot) {
		if (incoming) {
			*slot = load_svg_mem_handle(
				"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
				"<path fill='#fff' d='M6.62 10.79c1.44 2.83 3.76 5.14 6.59 6.59l2.2-2.2"
				"c.27-.27.67-.36 1.02-.24 1.12.37 2.33.57 3.57.57.55 0 1 .45 1 1V20c0 .55-.45 1-1 1"
				"-9.39 0-17-7.61-17-17 0-.55.45-1 1-1h3.5c.55 0 1 .45 1 1 0 1.25.2 2.45.57 3.57"
				".11.35.03.74-.25 1.02l-2.2 2.2z'/>"
				"<g transform='translate(10.5,1) scale(0.5)'>"
				"<path fill='#fff' d='M20 5.41L18.59 4 7 15.59V9H5v10h10v-2H8.41L20 5.41z'/>"
				"</g></svg>");
		} else {
			*slot = load_svg_mem_handle(
				"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
				"<path fill='#fff' d='M6.62 10.79c1.44 2.83 3.76 5.14 6.59 6.59l2.2-2.2"
				"c.27-.27.67-.36 1.02-.24 1.12.37 2.33.57 3.57.57.55 0 1 .45 1 1V20c0 .55-.45 1-1 1"
				"-9.39 0-17-7.61-17-17 0-.55.45-1 1-1h3.5c.55 0 1 .45 1 1 0 1.25.2 2.45.57 3.57"
				".11.35.03.74-.25 1.02l-2.2 2.2z'/>"
				"</svg>");
		}
	}
	return *slot;
}

static RsvgHandle *ref_svg_hangup(void) {
	static RsvgHandle *h = NULL;
	if (!h) {
		h = load_svg_mem_handle(
			"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
			"<path fill='#fff' d='M12 9c-1.6 0-3.15.25-4.6.72v3.1c0 .39-.23.74-.56.9-.98.49-1.87 1.12"
			"-2.66 1.85-.18.18-.43.28-.7.28-.28 0-.53-.11-.71-.29L.29 13.08c-.18-.17-.29-.42-.29-.7"
			" 0-.28.11-.53.29-.71C3.34 8.78 7.46 7 12 7s8.66 1.78 11.71 4.67c.18.18.29.43.29.71"
			" 0 .28-.11.53-.29.71l-2.48 2.48c-.18.18-.43.29-.71.29-.27 0-.52-.11-.7-.28-.79-.74"
			"-1.69-1.36-2.67-1.85-.33-.16-.56-.5-.56-.9v-3.1C15.15 9.25 13.6 9 12 9z'/>"
			"</svg>");
	}
	return h;
}

static void ref_draw_close_x(cairo_t *cr, double cx, double cy, double half,
		double lw, double r, double g, double b, double a) {
	cairo_save(cr);
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_set_line_width(cr, lw);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_move_to(cr, cx - half, cy - half);
	cairo_line_to(cr, cx + half, cy + half);
	cairo_move_to(cr, cx + half, cy - half);
	cairo_line_to(cr, cx - half, cy + half);
	cairo_stroke(cr);
	cairo_restore(cr);
}

/* Small round close chip; the call hit test uses x >= w-44, y <= 40, which
 * always covers this 26px chip placed at (w-28, 26). */
static void ref_draw_close_chip(cairo_t *cr, double cx, double cy, double radius,
		double bg_a, double fg_a) {
	cairo_arc(cr, cx, cy, radius, 0.0, 2.0 * M_PI);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, bg_a);
	cairo_fill(cr);
	ref_draw_close_x(cr, cx, cy, radius * 0.36, 1.4, 0.90, 0.90, 0.90, fg_a);
}

static void ref_draw_text_spaced(cairo_t *cr, const char *txt, double x, double y,
		double max_w, const char *font, double spacing,
		double r, double g, double b, double a, int align) {
	if (!txt || !txt[0]) return;
	PangoLayout *pl = pango_cairo_create_layout(cr);
	PangoFontDescription *fd = pango_font_description_from_string(font);
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, txt, -1);
	PangoAttrList *attrs = pango_attr_list_new();
	pango_attr_list_insert(attrs,
		pango_attr_letter_spacing_new((int)(spacing * PANGO_SCALE)));
	pango_layout_set_attributes(pl, attrs);
	pango_attr_list_unref(attrs);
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

static void ref_notif_fallback_draw(GtkDrawingArea *area, cairo_t *cr,
		int w, int h, gpointer data) {
	(void)area;
	(void)data;
	double sz = fmin((double)w, (double)h);
	double isz = sz * 0.50;
	if (isz < 14.0) isz = 14.0;
	ref_svg_draw(cr, ref_svg_music(),
		((double)w - isz) * 0.5, ((double)h - isz) * 0.5, isz, isz,
		0.90, 0.90, 0.90, 0.94);
}

static void ref_notif_progress_draw(GtkDrawingArea *area, cairo_t *cr,
		int w, int h, gpointer data) {
	(void)area;
	(void)data;
	if (w <= 0 || h <= 0) return;
	double bh = 2.0;
	double y = ((double)h - bh) * 0.5;
	if (y < 0.0) y = 0.0;
	cairo_rounded_rect(cr, 0.0, y, (double)w, bh, 1.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.12);
	cairo_fill(cr);
	double ratio = clamp_d(ref_notif_prog_ratio, 0.0, 1.0);
	if (ratio > 0.004) {
		double fw = (double)w * ratio;
		if (fw < 2.0) fw = 2.0;
		if (fw > (double)w) fw = (double)w;
		cairo_rounded_rect(cr, 0.0, y, fw, bh, 1.0);
		cairo_set_source_rgba(cr, 0.96, 0.96, 0.96, 0.94);
		cairo_fill(cr);
	}
}

static GtkWidget *build_call_page(struct bar_app *app) {
	GtkWidget *area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(area, TRUE);
	gtk_widget_set_vexpand(area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), on_call_card_draw, app, NULL);
	GtkGesture *click = gtk_gesture_click_new();
	g_signal_connect(click, "pressed", G_CALLBACK(on_call_card_pressed), app);
	gtk_widget_add_controller(area, GTK_EVENT_CONTROLLER(click));
	app->call_page = area;
	return area;
}

static GtkWidget *build_device_page(struct bar_app *app) {
	GtkWidget *area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(area, TRUE);
	gtk_widget_set_vexpand(area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), on_device_card_draw, app, NULL);
	app->device_page = area;
	return area;
}

static GtkWidget *build_notify_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(page, "ref-notify-page");
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_vexpand(page, TRUE);

	/* Main row: 44x44 rounded app-icon tile + app/title/body column. */
	GtkWidget *main_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
	gtk_widget_set_hexpand(main_row, TRUE);

	GtkWidget *icon_tile = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	/* Homogeneous so the single visible child gets the full 44px cell; the
	 * children must not hexpand, otherwise GtkBox propagates that expansion to
	 * the tile and pushes the text column to the far right. */
	gtk_box_set_homogeneous(GTK_BOX(icon_tile), TRUE);
	gtk_widget_add_css_class(icon_tile, "ref-notify-icon-tile");
	gtk_widget_set_size_request(icon_tile, 44, 44);
	gtk_widget_set_halign(icon_tile, GTK_ALIGN_START);
	gtk_widget_set_valign(icon_tile, GTK_ALIGN_CENTER);
	app->notify_icon = gtk_image_new();
	gtk_image_set_pixel_size(GTK_IMAGE(app->notify_icon), 30);
	/* Explicitly non-expanding: expand flags on children propagate up and
	 * would let GtkBox stretch the 44px tile cell across the whole row. */
	gtk_widget_set_hexpand(app->notify_icon, FALSE);
	gtk_widget_set_vexpand(app->notify_icon, FALSE);
	gtk_widget_set_halign(app->notify_icon, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(app->notify_icon, GTK_ALIGN_CENTER);
	GtkWidget *icon_fallback = gtk_drawing_area_new();
	gtk_widget_set_hexpand(icon_fallback, FALSE);
	gtk_widget_set_vexpand(icon_fallback, FALSE);
	gtk_widget_set_halign(icon_fallback, GTK_ALIGN_FILL);
	gtk_widget_set_valign(icon_fallback, GTK_ALIGN_FILL);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(icon_fallback),
		ref_notif_fallback_draw, app, NULL);
	gtk_widget_set_visible(icon_fallback, FALSE);
	g_object_set_data(G_OBJECT(app->notify_icon), "ref-fallback", icon_fallback);
	gtk_box_append(GTK_BOX(icon_tile), app->notify_icon);
	gtk_box_append(GTK_BOX(icon_tile), icon_fallback);

	GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
	gtk_widget_set_hexpand(col, TRUE);

	GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_hexpand(top, TRUE);
	app->notify_app_lbl = gtk_label_new("");
	gtk_widget_add_css_class(app->notify_app_lbl, "ref-notify-app");
	gtk_label_set_xalign(GTK_LABEL(app->notify_app_lbl), 0.0f);
	gtk_label_set_ellipsize(GTK_LABEL(app->notify_app_lbl), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars(GTK_LABEL(app->notify_app_lbl), 40);
	gtk_widget_set_hexpand(app->notify_app_lbl, TRUE);
	gtk_widget_set_valign(app->notify_app_lbl, GTK_ALIGN_CENTER);
	app->notify_time_lbl = gtk_label_new("");
	gtk_widget_add_css_class(app->notify_time_lbl, "ref-notify-time");
	gtk_widget_set_valign(app->notify_time_lbl, GTK_ALIGN_CENTER);
	gtk_widget_set_halign(app->notify_time_lbl, GTK_ALIGN_END);
	GtkWidget *close_b = gtk_button_new_with_label("󰅖");
	gtk_widget_add_css_class(close_b, "ref-notify-close");
	gtk_widget_set_focus_on_click(close_b, FALSE);
	gtk_widget_set_valign(close_b, GTK_ALIGN_CENTER);
	gtk_widget_set_tooltip_text(close_b, TR("关闭通知", "Dismiss notification"));
	g_signal_connect(close_b, "clicked", G_CALLBACK(on_notif_close_clicked), app);
	gtk_box_append(GTK_BOX(top), app->notify_app_lbl);
	gtk_box_append(GTK_BOX(top), app->notify_time_lbl);
	gtk_box_append(GTK_BOX(top), close_b);

	app->notify_sum_lbl = gtk_label_new("");
	gtk_widget_add_css_class(app->notify_sum_lbl, "ref-notify-title");
	gtk_label_set_xalign(GTK_LABEL(app->notify_sum_lbl), 0.0f);
	gtk_label_set_ellipsize(GTK_LABEL(app->notify_sum_lbl), PANGO_ELLIPSIZE_END);
	gtk_label_set_single_line_mode(GTK_LABEL(app->notify_sum_lbl), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(app->notify_sum_lbl), 44);
	gtk_widget_set_hexpand(app->notify_sum_lbl, TRUE);

	app->notify_body_lbl = gtk_label_new("");
	gtk_widget_add_css_class(app->notify_body_lbl, "ref-notify-body");
	gtk_label_set_xalign(GTK_LABEL(app->notify_body_lbl), 0.0f);
	gtk_label_set_wrap(GTK_LABEL(app->notify_body_lbl), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(app->notify_body_lbl), PANGO_WRAP_WORD_CHAR);
	gtk_label_set_lines(GTK_LABEL(app->notify_body_lbl), 2);
	gtk_label_set_ellipsize(GTK_LABEL(app->notify_body_lbl), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars(GTK_LABEL(app->notify_body_lbl), 54);
	gtk_widget_set_hexpand(app->notify_body_lbl, TRUE);

	gtk_box_append(GTK_BOX(col), top);
	gtk_box_append(GTK_BOX(col), app->notify_sum_lbl);
	gtk_box_append(GTK_BOX(col), app->notify_body_lbl);
	gtk_box_append(GTK_BOX(main_row), icon_tile);
	gtk_box_append(GTK_BOX(main_row), col);
	gtk_box_append(GTK_BOX(page), main_row);

	/* Low-key action chips (bottom-right); hidden when there are none. */
	app->notify_actions_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(app->notify_actions_box, "ref-notify-actions");
	gtk_widget_set_halign(app->notify_actions_box, GTK_ALIGN_END);

	/* Inline reply row: rounded entry + light send button. */
	app->notify_reply_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_add_css_class(app->notify_reply_box, "ref-notify-reply");
	app->notify_reply_entry = gtk_entry_new();
	gtk_widget_set_hexpand(app->notify_reply_entry, TRUE);
	gtk_widget_add_css_class(app->notify_reply_entry, "ref-notify-entry");
	app->notify_reply_send = gtk_button_new_with_label(TR("发送", "Send"));
	gtk_widget_add_css_class(app->notify_reply_send, "ref-notify-send");
	gtk_widget_set_focus_on_click(app->notify_reply_send, FALSE);
	gtk_widget_set_valign(app->notify_reply_send, GTK_ALIGN_CENTER);
	g_signal_connect(app->notify_reply_entry, "activate",
		G_CALLBACK(on_notif_reply_send), app);
	g_signal_connect(app->notify_reply_send, "clicked",
		G_CALLBACK(on_notif_reply_send), app);
	island_entry_watch_focus(app, app->notify_reply_entry);
	gtk_box_append(GTK_BOX(app->notify_reply_box), app->notify_reply_entry);
	gtk_box_append(GTK_BOX(app->notify_reply_box), app->notify_reply_send);
	gtk_widget_set_visible(app->notify_reply_box, FALSE);
	gtk_widget_set_visible(app->notify_actions_box, FALSE);

	gtk_box_append(GTK_BOX(page), app->notify_actions_box);
	gtk_box_append(GTK_BOX(page), app->notify_reply_box);
	/* Spacer keeps the progress line pinned to the card's bottom edge when
	 * there are no actions / no inline reply. */
	GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_vexpand(spacer, TRUE);
	gtk_box_append(GTK_BOX(page), spacer);

	GtkWidget *progress = gtk_drawing_area_new();
	gtk_widget_add_css_class(progress, "ref-notify-progress");
	gtk_widget_set_size_request(progress, -1, 2);
	gtk_widget_set_valign(progress, GTK_ALIGN_END);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(progress),
		ref_notif_progress_draw, app, NULL);
	g_object_set_data(G_OBJECT(page), "ref-notify-progress", progress);
	gtk_box_append(GTK_BOX(page), progress);

	app->notify_page = page;
	return page;
}

static GtkWidget *build_power_page(struct bar_app *app) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_add_css_class(page, "di-page");
	gtk_widget_set_hexpand(page, TRUE);
	gtk_box_set_homogeneous(GTK_BOX(page), TRUE);

	const char *icons[5] = {"󰌾", "󰍃", "󰤄", "󰜉", "󰐥"};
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
	fprintf(fp, "island_hover_open=%d\n", app->island_hover_open ? 1 : 0);
	fprintf(fp, "island_compact_controls=%d\n", app->island_compact_controls ? 1 : 0);
	fprintf(fp, "media_lyrics_enabled=%d\n", app->media_lyrics_enabled ? 1 : 0);
	fprintf(fp, "widgets_snap=%d\n", app->widgets_snap ? 1 : 0);
	fprintf(fp, "widgets_grid=%d\n", app->widgets_grid);
	fclose(fp);
}

static void load_bar_settings(struct bar_app *app) {
	if (!app) return;
	app->bar_glass = true;
	app->bar_glass_radius = 20;
	app->bar_glass_alpha = 0.90;
	app->bar_glass_blur = 1.00;
	app->bar_style = 1;
	/* Reference defaults to hoverToOpen, but hover-expanding the top bar the
	 * moment the pointer crosses it feels like a glitch in a desktop bar.
	 * Default to click-to-open (hover remains available in Settings). */
	app->island_hover_open = false;
	app->island_compact_controls = false;
	app->media_lyrics_enabled = true;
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
		if (sscanf(line, "is_light_theme=%d", &iv) == 1) {
			app->is_light_theme = (iv != 0);
		} else if (sscanf(line, "island_hover_open=%d", &iv) == 1) {
			app->island_hover_open = (iv != 0);
		} else if (sscanf(line, "island_compact_controls=%d", &iv) == 1) {
			app->island_compact_controls = (iv != 0);
		} else if (sscanf(line, "media_lyrics_enabled=%d", &iv) == 1) {
			app->media_lyrics_enabled = (iv != 0);
		} else if (sscanf(line, "widgets_snap=%d", &iv) == 1) {
			app->widgets_snap = (iv != 0);
		} else if (sscanf(line, "widgets_grid=%d", &iv) == 1) {
			if (iv == 8 || iv == 16 || iv == 24 || iv == 32) app->widgets_grid = iv;
		}
	}
	fclose(fp);
}

static gboolean on_island_hover_open_toggled(GtkSwitch *sw, gboolean state, gpointer user_data) {
	(void)sw;
	struct bar_app *app = user_data;
	app->island_hover_open = state;
	if (!state) {
		app->island_opened_by_hover = false;
		if (app->island_leave_timeout) {
			g_source_remove(app->island_leave_timeout);
			app->island_leave_timeout = 0;
		}
	}
	save_bar_settings(app);
	if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
	return FALSE;
}

static gboolean on_island_compact_toggled(GtkSwitch *sw, gboolean state, gpointer user_data) {
	struct bar_app *app = user_data;
	app->island_compact_controls = state;
	GtkWidget *pair = (GTK_WIDGET(sw) == app->home_compact_sw_a)
		? app->home_compact_sw_b : app->home_compact_sw_a;
	if (pair && gtk_switch_get_active(GTK_SWITCH(pair)) != state) {
		g_signal_handlers_block_by_func(pair,
			G_CALLBACK(on_island_compact_toggled), app);
		gtk_switch_set_active(GTK_SWITCH(pair), state);
		g_signal_handlers_unblock_by_func(pair,
			G_CALLBACK(on_island_compact_toggled), app);
	}
	save_bar_settings(app);
	if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
	return FALSE;
}

static gboolean on_media_lyrics_toggled(GtkSwitch *sw, gboolean state, gpointer user_data) {
	(void)sw;
	struct bar_app *app = user_data;
	app->media_lyrics_enabled = state;
	if (!state) {
		app->show_lyrics = false;
		app->lyric_key[0] = '\0';
		lyrics_clear(app);
		app->lyric_loading = false;
		lyrics_sync_button(app);
		if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
	} else {
		lyrics_request(app);
	}
	save_bar_settings(app);
	return FALSE;
}




static void sync_bar_glass_blur(struct bar_app *app) {
	if (!app) return;
	/* Bar frosted glass applies ONLY to the default bar style (bar_style == 0) */
	if (false) {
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



static void about_refresh_labels(struct bar_app *app, GtkWidget *about_card);


static void stg_section_meta(const char *key, const char **title, const char **sub) {
	if (key && strcmp(key, "media") == 0) {
		*title = TR("媒体", "Player");
		*sub = TR("播放器面板、收起形态与同步歌词", "Player panel, compact controls and synced lyrics");
	} else if (key && strcmp(key, "panels") == 0) {
		*title = TR("面板", "Panels");
		*sub = TR("网络、壁纸与快捷面板入口", "Network, wallpaper and quick panels");
	} else if (key && strcmp(key, "display") == 0) {
		*title = TR("显示", "Display");
		*sub = TR("分辨率与刷新率", "Resolution and refresh rate");
	} else if (key && strcmp(key, "about") == 0) {
		*title = TR("关于本机", "About");
		*sub = TR("系统与硬件信息", "System and hardware information");
	} else {
		*title = TR("外观", "Appearance");
		*sub = TR("主题、展开方式与界面材质", "Theme, opening behaviour and surface");
	}
}

static void on_stg_nav_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	GtkStack *stk = GTK_STACK(g_object_get_data(G_OBJECT(btn), "settings-stack"));
	const char *page_name = g_object_get_data(G_OBJECT(btn), "settings-page");
	GtkWidget *nav = GTK_WIDGET(g_object_get_data(G_OBJECT(btn), "settings-nav"));
	if (stk && page_name) {
		gtk_stack_set_visible_child_name(stk, page_name);
		const char *title = NULL, *sub = NULL;
		stg_section_meta(page_name, &title, &sub);
		if (app && app->home_title_lbl && title) {
			gtk_label_set_text(GTK_LABEL(app->home_title_lbl), title);
		}
		if (app && app->home_sub_lbl && sub) {
			gtk_label_set_text(GTK_LABEL(app->home_sub_lbl), sub);
		}
		if (app && strcmp(page_name, "about") == 0) {
			if (app->home_about_card) about_refresh_labels(app, app->home_about_card);
			about_v100_trigger_sweep(app);
		}
		if (app && strcmp(page_name, "display") == 0) {
			sync_display_controls(app);
		}
	}
	if (nav) {
		for (GtkWidget *c = gtk_widget_get_first_child(nav); c;
				c = gtk_widget_get_next_sibling(c)) {
			if (!GTK_IS_BUTTON(c)) continue;
			if (c == GTK_WIDGET(btn)) gtk_widget_add_css_class(c, "stg-nav-active");
			else gtk_widget_remove_css_class(c, "stg-nav-active");
		}
	}
}

static void on_stg_theme_clicked(GtkButton *btn, gpointer user_data) {
	struct bar_app *app = user_data;
	if (!app) return;
	int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "seg-index"));
	bool want_light = (idx == 1);
	stg_seg_set_active(btn);
	if (app->is_light_theme != want_light) {
		app->is_light_theme = want_light;
		start_theme_transition(app, false);
		save_bar_settings(app);
	}
}

static void on_stg_open_wifi_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (app) show_island(app, ISLAND_NETWORK, app->notch_btn);
}

static void on_stg_open_bt_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (app) show_island(app, ISLAND_BLUETOOTH, app->notch_btn);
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
	gtk_stack_set_transition_duration(GTK_STACK(app->win_hub_stack), 220);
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



static void on_stg_open_media_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (!app) return;
	show_island(app, ISLAND_SINGLE_HUB, app->notch_btn);
	hub_apply_view(app, 1);
}

static GtkWidget *make_stg_kv_row(const char *key, GtkWidget **out_val) {
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_add_css_class(row, "stg-kv-row");
	gtk_widget_set_hexpand(row, TRUE);
	GtkWidget *kl = gtk_label_new(key);
	gtk_widget_add_css_class(kl, "stg-kv-key");
	gtk_widget_set_halign(kl, GTK_ALIGN_START);
	gtk_widget_set_size_request(kl, 92, -1);
	GtkWidget *vl = gtk_label_new("--");
	gtk_widget_add_css_class(vl, "stg-kv-val");
	gtk_widget_set_hexpand(vl, TRUE);
	gtk_widget_set_halign(vl, GTK_ALIGN_END);
	gtk_label_set_ellipsize(GTK_LABEL(vl), PANGO_ELLIPSIZE_END);
	gtk_label_set_selectable(GTK_LABEL(vl), TRUE);
	gtk_widget_set_tooltip_text(vl, "--");
	gtk_box_append(GTK_BOX(row), kl);
	gtk_box_append(GTK_BOX(row), vl);
	if (out_val) *out_val = vl;
	return row;
}

static GtkWidget *build_home_page(struct bar_app *app) {
	app->bar_glass = true;
	app->bar_glass_radius = 20;
	app->bar_glass_alpha = 0.90;
	app->bar_glass_blur = 1.00;

	GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(root, "stg-root");
	gtk_widget_set_hexpand(root, TRUE);
	gtk_widget_set_vexpand(root, TRUE);

	/* ------------------------------------------------------------- Sidebar */
	GtkWidget *sidebar_bg = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(sidebar_bg, "stg-sidebar");
	gtk_widget_set_size_request(sidebar_bg, 176, -1);
	gtk_widget_set_hexpand(sidebar_bg, FALSE);
	gtk_widget_set_vexpand(sidebar_bg, TRUE);

	GtkWidget *side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(side, TRUE);
	gtk_widget_set_vexpand(side, TRUE);
	gtk_widget_set_margin_start(side, 12);
	gtk_widget_set_margin_end(side, 12);
	gtk_widget_set_margin_top(side, 12);
	gtk_widget_set_margin_bottom(side, 10);

	GtkWidget *brand = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_margin_start(brand, 4);
	gtk_widget_set_margin_bottom(brand, 6);
	GtkWidget *brand_tile = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(brand_tile, "stg-brand-tile");
	gtk_widget_set_size_request(brand_tile, 28, 28);
	gtk_widget_set_hexpand(brand_tile, FALSE);
	gtk_widget_set_valign(brand_tile, GTK_ALIGN_CENTER);
	GtkWidget *brand_k = gtk_label_new("K");
	gtk_widget_set_hexpand(brand_k, TRUE);
	gtk_widget_set_halign(brand_k, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(brand_tile), brand_k);
	GtkWidget *brand_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_valign(brand_txt, GTK_ALIGN_CENTER);
	GtkWidget *brand_name = gtk_label_new("Kasumi");
	gtk_widget_add_css_class(brand_name, "stg-brand-name");
	gtk_widget_set_halign(brand_name, GTK_ALIGN_START);
	GtkWidget *brand_sub = gtk_label_new("Dynamic Island");
	gtk_widget_add_css_class(brand_sub, "stg-brand-sub");
	gtk_widget_set_halign(brand_sub, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(brand_txt), brand_name);
	gtk_box_append(GTK_BOX(brand_txt), brand_sub);
	gtk_box_append(GTK_BOX(brand), brand_tile);
	gtk_box_append(GTK_BOX(brand), brand_txt);
	gtk_box_append(GTK_BOX(side), brand);

	/* Stack is created before the nav so each nav button can carry its page
	 * and stack pointers as object data. */
	GtkWidget *stk = gtk_stack_new();
	gtk_stack_set_transition_type(GTK_STACK(stk), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(stk), 150);
	gtk_stack_set_hhomogeneous(GTK_STACK(stk), FALSE);
	gtk_stack_set_vhomogeneous(GTK_STACK(stk), FALSE);
	gtk_widget_set_hexpand(stk, TRUE);
	gtk_widget_set_vexpand(stk, TRUE);
	app->home_stack = stk;

	static const char *const tab_keys[5] = {
		"appearance", "media", "panels", "display", "about"
	};
	static const char *const tab_icons[5] = {
		"󰸌", "󰎈", "󰕾", "󰍹", "󰋼"
	};
	const char *tab_labels[5] = {
		TR("外观", "Appearance"),
		TR("媒体", "Player"),
		TR("面板", "Panels"),
		TR("显示", "Display"),
		TR("关于", "About"),
	};

	GtkWidget *nav = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(nav, TRUE);
	app->home_nav = nav;
	for (int i = 0; i < 5; i++) {
		GtkWidget *b = gtk_button_new();
		gtk_widget_add_css_class(b, "stg-nav");
		if (i == 0) gtk_widget_add_css_class(b, "stg-nav-active");
		gtk_widget_set_focus_on_click(b, FALSE);
		gtk_widget_set_cursor_from_name(b, "pointer");
		GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 11);
		gtk_widget_set_hexpand(row, TRUE);
		GtkWidget *ico = gtk_label_new(tab_icons[i]);
		gtk_widget_add_css_class(ico, "stg-nav-ico");
		gtk_widget_set_valign(ico, GTK_ALIGN_CENTER);
		GtkWidget *lbl = gtk_label_new(tab_labels[i]);
		gtk_widget_set_hexpand(lbl, TRUE);
		gtk_widget_set_halign(lbl, GTK_ALIGN_START);
		gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
		gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
		gtk_box_append(GTK_BOX(row), ico);
		gtk_box_append(GTK_BOX(row), lbl);
		gtk_button_set_child(GTK_BUTTON(b), row);
		g_object_set_data(G_OBJECT(b), "settings-stack", stk);
		g_object_set_data(G_OBJECT(b), "settings-page", (gpointer)tab_keys[i]);
		g_object_set_data(G_OBJECT(b), "settings-nav", nav);
		g_signal_connect(b, "clicked", G_CALLBACK(on_stg_nav_clicked), app);
		gtk_box_append(GTK_BOX(nav), b);
	}
	gtk_box_append(GTK_BOX(side), nav);

	GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_vexpand(spacer, TRUE);
	gtk_box_append(GTK_BOX(side), spacer);

	GtkWidget *sep = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(sep, "stg-sep");
	gtk_widget_set_margin_bottom(sep, 8);
	gtk_box_append(GTK_BOX(side), sep);

	app->home_back_btn = gtk_button_new();
	gtk_widget_add_css_class(app->home_back_btn, "stg-back");
	gtk_widget_set_focus_on_click(app->home_back_btn, FALSE);
	gtk_widget_set_cursor_from_name(app->home_back_btn, "pointer");
	{
		GtkWidget *brow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
		gtk_widget_set_hexpand(brow, TRUE);
		GtkWidget *arrow = gtk_label_new("←");
		GtkWidget *bl = gtk_label_new(TR("返回灵动岛", "Back to island"));
		gtk_widget_set_halign(bl, GTK_ALIGN_START);
		gtk_box_append(GTK_BOX(brow), arrow);
		gtk_box_append(GTK_BOX(brow), bl);
		gtk_button_set_child(GTK_BUTTON(app->home_back_btn), brow);
	}
	g_signal_connect(app->home_back_btn, "clicked", G_CALLBACK(on_home_back_clicked), app);
	gtk_box_append(GTK_BOX(side), app->home_back_btn);

	GtkWidget *cfgpath = gtk_label_new("~/.config/kasumi");
	gtk_widget_add_css_class(cfgpath, "stg-config-path");
	gtk_widget_set_halign(cfgpath, GTK_ALIGN_START);
	gtk_widget_set_margin_start(cfgpath, 6);
	gtk_widget_set_margin_top(cfgpath, 2);
	gtk_label_set_ellipsize(GTK_LABEL(cfgpath), PANGO_ELLIPSIZE_MIDDLE);
	gtk_box_append(GTK_BOX(side), cfgpath);

	gtk_box_append(GTK_BOX(sidebar_bg), side);
	gtk_box_append(GTK_BOX(root), sidebar_bg);

	/* ------------------------------------------------------------- Content */
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(content, TRUE);
	gtk_widget_set_vexpand(content, TRUE);

	GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_set_margin_start(header, 20);
	gtk_widget_set_margin_end(header, 18);
	gtk_widget_set_margin_top(header, 14);
	gtk_widget_set_valign(header, GTK_ALIGN_START);
	GtkWidget *h_titles = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(h_titles, TRUE);
	const char *init_title = NULL, *init_sub = NULL;
	stg_section_meta("appearance", &init_title, &init_sub);
	app->home_title_lbl = gtk_label_new(init_title);
	gtk_widget_add_css_class(app->home_title_lbl, "stg-title");
	gtk_widget_set_halign(app->home_title_lbl, GTK_ALIGN_START);
	app->home_sub_lbl = gtk_label_new(init_sub);
	gtk_widget_add_css_class(app->home_sub_lbl, "stg-subtitle");
	gtk_widget_set_halign(app->home_sub_lbl, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(h_titles), app->home_title_lbl);
	gtk_box_append(GTK_BOX(h_titles), app->home_sub_lbl);
	GtkWidget *close_btn = gtk_button_new_with_label("󰅖");
	gtk_widget_add_css_class(close_btn, "stg-close");
	gtk_widget_set_tooltip_text(close_btn, TR("关闭", "Close"));
	gtk_widget_set_valign(close_btn, GTK_ALIGN_CENTER);
	gtk_widget_set_focus_on_click(close_btn, FALSE);
	g_signal_connect(close_btn, "clicked", G_CALLBACK(on_panel_close_clicked), app);
	gtk_box_append(GTK_BOX(header), h_titles);
	gtk_box_append(GTK_BOX(header), close_btn);
	gtk_box_append(GTK_BOX(content), header);

	/* ----------------------------------------------------- Appearance page */
	GtkWidget *ap_page = NULL;
	GtkWidget *ap_scroll = stg_scroll_page_new(&ap_page);
	{
		GtkWidget *grp = stg_group_new(TR("主题", "Theme"),
			TR("灵动岛固定使用 OLED 深色表面；此选项同时调整顶栏与强调色。",
			   "The island keeps its OLED dark surface; this also tints the bar and accents."));
		const char *theme_opts[2] = { TR("深色", "Dark"), TR("浅色", "Light") };
		GtkWidget *seg = stg_make_seg(theme_opts, 2, app->is_light_theme ? 1 : 0,
			G_CALLBACK(on_stg_theme_clicked), app);
		gtk_box_append(GTK_BOX(grp),
			stg_make_row("󰸌", TR("明暗主题", "Theme"), TR("深色 / 浅色", "Dark / light"), seg));
		gtk_box_append(GTK_BOX(ap_page), grp);
	}
	{
		GtkWidget *grp = stg_group_new(TR("展开与收起", "Opening"),
			TR("鼠标悬停与收起态播放器的行为。", "Hover opening and the compact media pill."));
		GtkWidget *hover_sw = stg_make_switch(app->island_hover_open,
			G_CALLBACK(on_island_hover_open_toggled), app);
		gtk_box_append(GTK_BOX(grp),
			stg_make_row("󰍹", TR("悬停展开灵动岛", "Expand on hover"),
				TR("鼠标移入顶栏时自动展开；关闭后点击展开", "Open when the pointer enters the bar; click to open when off"),
				hover_sw));
		GtkWidget *compact_sw = stg_make_switch(app->island_compact_controls,
			G_CALLBACK(on_island_compact_toggled), app);
		app->home_compact_sw_a = compact_sw;
		gtk_box_append(GTK_BOX(grp),
			stg_make_row("󰎈", TR("收起时显示播放控制", "Compact media controls"),
				TR("收起态胶囊显示上一首 / 播放 / 下一首", "Show previous / play / next in the collapsed pill"),
				compact_sw));
		gtk_box_append(GTK_BOX(ap_page), grp);
	}
	gtk_stack_add_named(GTK_STACK(stk), ap_scroll, "appearance");

	/* --------------------------------------------------------- Media page */
	GtkWidget *md_page = NULL;
	GtkWidget *md_scroll = stg_scroll_page_new(&md_page);
	{
		GtkWidget *grp = stg_group_new(TR("播放器", "Player"),
			TR("媒体面板的收起形态、歌词与快捷入口。", "Compact form, lyrics and quick entry for the media panel."));
		GtkWidget *compact_sw = stg_make_switch(app->island_compact_controls,
			G_CALLBACK(on_island_compact_toggled), app);
		app->home_compact_sw_b = compact_sw;
		gtk_box_append(GTK_BOX(grp),
			stg_make_row("󰎈", TR("收起时显示播放控制", "Compact media controls"),
				TR("收起态胶囊显示上一首 / 播放 / 下一首", "Show previous / play / next in the collapsed pill"),
				compact_sw));
		GtkWidget *lyrics_sw = stg_make_switch(app->media_lyrics_enabled,
			G_CALLBACK(on_media_lyrics_toggled), app);
		gtk_box_append(GTK_BOX(grp),
			stg_make_row("󰨖", TR("媒体歌词", "Media lyrics"),
				TR("网易云 / LRCLIB 同步歌词；关闭后刷新为频谱", "NetEase / LRCLIB synced lyrics; spectrum when off"),
				lyrics_sw));
		gtk_box_append(GTK_BOX(md_page), grp);
	}
	{
		GtkWidget *grp = stg_group_new(TR("快捷入口", "Quick entry"), NULL);
		gtk_box_append(GTK_BOX(grp),
			stg_make_link_row("󰎈", TR("打开媒体面板", "Open media panel"),
				TR("封面、进度、频谱与三列音量表", "Cover, seek, spectrum and three-column meters"),
				G_CALLBACK(on_stg_open_media_clicked), app));
		gtk_box_append(GTK_BOX(md_page), grp);
	}
	gtk_stack_add_named(GTK_STACK(stk), md_scroll, "media");

	/* -------------------------------------------------------- Panels page */
	GtkWidget *pn_page = NULL;
	GtkWidget *pn_scroll = stg_scroll_page_new(&pn_page);
	{
		GtkWidget *grp = stg_group_new(TR("连接", "Connections"),
			TR("Wi-Fi 与蓝牙面板；顶部芯片与这里打开的是同一个面板。",
			   "Wi-Fi and Bluetooth panels; the top chips open the same panel."));
		gtk_box_append(GTK_BOX(grp),
			stg_make_link_row("󰤨", "Wi-Fi",
				TR("查看网络列表、当前连接与信号强度", "Networks, current link and signal strength"),
				G_CALLBACK(on_stg_open_wifi_clicked), app));
		gtk_box_append(GTK_BOX(grp),
			stg_make_link_row("󰂯", TR("蓝牙", "Bluetooth"),
				TR("扫描、配对并连接蓝牙设备", "Scan, pair and connect Bluetooth devices"),
				G_CALLBACK(on_stg_open_bt_clicked), app));
		gtk_box_append(GTK_BOX(pn_page), grp);
	}
	{
		GtkWidget *grp = stg_group_new(TR("桌面", "Desktop"), NULL);
		gtk_box_append(GTK_BOX(grp),
			stg_make_link_row("󰸉", TR("壁纸库", "Wallpaper library"),
				TR("浏览并更换桌面壁纸", "Browse and change desktop wallpapers"),
				G_CALLBACK(on_hub_wallpaper_clicked), app));
		gtk_box_append(GTK_BOX(pn_page), grp);
	}
	gtk_stack_add_named(GTK_STACK(stk), pn_scroll, "panels");

	/* ------------------------------------------------------- Display page */
	GtkWidget *dp_page = NULL;
	GtkWidget *dp_scroll = stg_scroll_page_new(&dp_page);
	{
		GtkWidget *grp = stg_group_new(TR("显示器", "Display"),
			TR("分辨率与刷新率来自显示器的真实模式；点击应用后立即切换。",
			   "Resolution and refresh rate come from the monitor's real modes; Apply switches immediately."));
		GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
		gtk_widget_add_css_class(card, "stg-hero");
		gtk_widget_set_hexpand(card, TRUE);

		app->disp_preview_area = gtk_drawing_area_new();
		gtk_widget_set_size_request(app->disp_preview_area, 188, 148);
		gtk_widget_set_valign(app->disp_preview_area, GTK_ALIGN_CENTER);
		gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->disp_preview_area),
			on_disp_preview_draw, app, NULL);
		gtk_box_append(GTK_BOX(card), app->disp_preview_area);

		GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
		gtk_widget_set_hexpand(right, TRUE);
		gtk_widget_set_valign(right, GTK_ALIGN_CENTER);

		GtkWidget *res_lbl = gtk_label_new(TR("分辨率", "Resolution"));
		gtk_widget_add_css_class(res_lbl, "stg-group-label");
		gtk_widget_set_halign(res_lbl, GTK_ALIGN_START);
		gtk_box_append(GTK_BOX(right), res_lbl);

		app->disp_preset_grid = gtk_grid_new();
		gtk_grid_set_row_spacing(GTK_GRID(app->disp_preset_grid), 8);
		gtk_grid_set_column_spacing(GTK_GRID(app->disp_preset_grid), 8);
		gtk_grid_set_column_homogeneous(GTK_GRID(app->disp_preset_grid), TRUE);
		app->disp_built_src_count = -1;
		GtkWidget *p_scroll = gtk_scrolled_window_new();
		gtk_widget_add_css_class(p_scroll, "stg-scroll");
		gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(p_scroll),
			GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
		gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(p_scroll), 150);
		gtk_widget_set_size_request(p_scroll, -1, 156);
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(p_scroll),
			app->disp_preset_grid);
		gtk_box_append(GTK_BOX(right), p_scroll);

		GtkWidget *hz_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
		GtkWidget *hz_lbl = gtk_label_new(TR("刷新率", "Refresh rate"));
		gtk_widget_add_css_class(hz_lbl, "stg-row-detail");
		gtk_widget_set_size_request(hz_lbl, 64, -1);
		app->disp_hz_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 60.0, 240.0, 1.0);
		gtk_widget_add_css_class(app->disp_hz_scale, "stg-scale");
		gtk_widget_set_hexpand(app->disp_hz_scale, TRUE);
		gtk_scale_set_draw_value(GTK_SCALE(app->disp_hz_scale), FALSE);
		gtk_range_set_value(GTK_RANGE(app->disp_hz_scale),
			(app->out_mhz > 0) ? (app->out_mhz / 1000.0) : 60.0);
		g_signal_connect(app->disp_hz_scale, "value-changed",
			G_CALLBACK(on_disp_hz_scale_changed), app);
		char hzb[16];
		snprintf(hzb, sizeof(hzb), "%d Hz",
			(app->out_mhz > 0) ? (app->out_mhz / 1000) : 60);
		app->disp_hz_lbl = gtk_label_new(hzb);
		gtk_widget_add_css_class(app->disp_hz_lbl, "disp-preset-dim");
		gtk_widget_set_size_request(app->disp_hz_lbl, 48, -1);
		gtk_box_append(GTK_BOX(hz_row), hz_lbl);
		gtk_box_append(GTK_BOX(hz_row), app->disp_hz_scale);
		gtk_box_append(GTK_BOX(hz_row), app->disp_hz_lbl);
		gtk_box_append(GTK_BOX(right), hz_row);

		/* Hidden spin buttons stay in sync with the preset grid and the
		 * refresh slider; the Apply callback drives the compositor IPC. */
		app->menu_w_spin = gtk_spin_button_new_with_range(DISP_MIN_W, DISP_MAX_W, 10);
		app->menu_h_spin = gtk_spin_button_new_with_range(DISP_MIN_H, DISP_MAX_H, 10);
		app->menu_hz_spin = gtk_spin_button_new_with_range(DISP_MIN_HZ, DISP_MAX_HZ, 1);
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_w_spin),
			(app->out_w > 0) ? app->out_w : 1920);
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_h_spin),
			(app->out_h > 0) ? app->out_h : 1200);
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->menu_hz_spin),
			(app->out_mhz > 0) ? (app->out_mhz / 1000) : 60);
		gtk_widget_set_visible(app->menu_w_spin, FALSE);
		gtk_widget_set_visible(app->menu_h_spin, FALSE);
		gtk_widget_set_visible(app->menu_hz_spin, FALSE);
		gtk_box_append(GTK_BOX(right), app->menu_w_spin);
		gtk_box_append(GTK_BOX(right), app->menu_h_spin);
		gtk_box_append(GTK_BOX(right), app->menu_hz_spin);

		GtkWidget *apply_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
		gtk_widget_set_margin_top(apply_row, 2);
		char cur_buf[128];
		snprintf(cur_buf, sizeof(cur_buf), "%s %d × %d @ %dHz",
			TR("当前：", "Current:"),
			(app->out_w > 0) ? app->out_w : 1920,
			(app->out_h > 0) ? app->out_h : 1200,
			(app->out_mhz > 0) ? (int)lround((double)app->out_mhz / 1000.0) : 60);
		app->disp_cur_lbl = gtk_label_new(cur_buf);
		gtk_widget_add_css_class(app->disp_cur_lbl, "stg-row-detail");
		gtk_widget_set_hexpand(app->disp_cur_lbl, TRUE);
		gtk_widget_set_halign(app->disp_cur_lbl, GTK_ALIGN_START);
		gtk_label_set_ellipsize(GTK_LABEL(app->disp_cur_lbl), PANGO_ELLIPSIZE_END);
		GtkWidget *apply_btn = gtk_button_new_with_label(TR("应用", "Apply"));
		gtk_widget_add_css_class(apply_btn, "conn-btn-primary");
		gtk_widget_set_focus_on_click(apply_btn, FALSE);
		gtk_widget_set_cursor_from_name(apply_btn, "pointer");
		gtk_widget_set_size_request(apply_btn, 96, -1);
		g_signal_connect(apply_btn, "clicked", G_CALLBACK(on_disp_apply_clicked), app);
		gtk_box_append(GTK_BOX(apply_row), app->disp_cur_lbl);
		gtk_box_append(GTK_BOX(apply_row), apply_btn);
		gtk_box_append(GTK_BOX(right), apply_row);

		gtk_box_append(GTK_BOX(card), right);
		gtk_box_append(GTK_BOX(grp), card);
		gtk_box_append(GTK_BOX(dp_page), grp);
		sync_disp_preset_ui(app);
	}
	gtk_stack_add_named(GTK_STACK(stk), dp_scroll, "display");

	/* --------------------------------------------------------- About page */
	GtkWidget *ab_page = NULL;
	GtkWidget *ab_scroll = stg_scroll_page_new(&ab_page);
	{
		GtkWidget *grp = stg_group_new(TR("系统信息", "System"),
			TR("Kasumi Desktop 与当前硬件/系统状态。", "Kasumi Desktop and the current system / hardware state."));
		GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
		gtk_widget_add_css_class(hero, "stg-hero");
		gtk_widget_set_hexpand(hero, TRUE);
		GtkWidget *logo = make_vector_icon(app, NULL, NULL, 40, ICON_ARCH);
		gtk_widget_set_valign(logo, GTK_ALIGN_CENTER);
		GtkWidget *htxt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
		gtk_widget_set_valign(htxt, GTK_ALIGN_CENTER);
		GtkWidget *aname = gtk_label_new("Kasumi Desktop");
		gtk_widget_add_css_class(aname, "stg-hero-title");
		gtk_widget_set_halign(aname, GTK_ALIGN_START);
		char os_pretty[128];
		about_read_os_pretty_name(os_pretty, sizeof(os_pretty));
		char os_sub[192];
		snprintf(os_sub, sizeof(os_sub), "%s · Wayland (wlroots)", os_pretty);
		GtkWidget *asub = gtk_label_new(os_sub);
		gtk_widget_add_css_class(asub, "stg-hero-sub");
		gtk_widget_set_halign(asub, GTK_ALIGN_START);
		gtk_widget_set_hexpand(htxt, TRUE);
		gtk_box_append(GTK_BOX(htxt), aname);
		gtk_box_append(GTK_BOX(htxt), asub);
		GtkWidget *v100_badge = gtk_drawing_area_new();
		gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(v100_badge), 124);
		gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(v100_badge), 44);
		gtk_widget_set_valign(v100_badge, GTK_ALIGN_CENTER);
		gtk_widget_set_halign(v100_badge, GTK_ALIGN_END);
		gtk_widget_set_tooltip_text(v100_badge, TR("Kasumi V100 · 点击重播像素扫光", "Kasumi V100 · Click to replay sweep"));
		gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(v100_badge),
			on_about_v100_badge_draw, app, NULL);
		GtkEventController *v100_mot = gtk_event_controller_motion_new();
		g_signal_connect(v100_mot, "enter", G_CALLBACK(on_about_v100_badge_enter), app);
		gtk_widget_add_controller(v100_badge, v100_mot);
		GtkGesture *v100_clk = gtk_gesture_click_new();
		g_signal_connect(v100_clk, "pressed", G_CALLBACK(on_about_v100_badge_pressed), app);
		gtk_widget_add_controller(v100_badge, GTK_EVENT_CONTROLLER(v100_clk));
		app->about_v100_badge = v100_badge;
		app->about_v100_sweep = 1.0;
		gtk_box_append(GTK_BOX(hero), logo);
		gtk_box_append(GTK_BOX(hero), htxt);
		gtk_box_append(GTK_BOX(hero), v100_badge);
		gtk_box_append(GTK_BOX(grp), hero);

		GtkWidget *ab_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
		gtk_widget_add_css_class(ab_card, "stg-kv-card");
		gtk_widget_set_hexpand(ab_card, TRUE);
		GtkWidget *v_host = NULL, *v_kernel = NULL, *v_cpu = NULL;
		GtkWidget *v_mem = NULL, *v_res = NULL, *v_up = NULL;
		gtk_box_append(GTK_BOX(ab_card), make_stg_kv_row(TR("主机名", "Host"), &v_host));
		gtk_box_append(GTK_BOX(ab_card), make_stg_kv_row(TR("内核版本", "Kernel"), &v_kernel));
		gtk_box_append(GTK_BOX(ab_card), make_stg_kv_row(TR("处理器", "CPU"), &v_cpu));
		gtk_box_append(GTK_BOX(ab_card), make_stg_kv_row(TR("内存", "Memory"), &v_mem));
		gtk_box_append(GTK_BOX(ab_card), make_stg_kv_row(TR("分辨率", "Display"), &v_res));
		gtk_box_append(GTK_BOX(ab_card), make_stg_kv_row(TR("运行时间", "Uptime"), &v_up));
		g_object_set_data(G_OBJECT(ab_card), "about-host", v_host);
		g_object_set_data(G_OBJECT(ab_card), "about-kernel", v_kernel);
		g_object_set_data(G_OBJECT(ab_card), "about-cpu", v_cpu);
		g_object_set_data(G_OBJECT(ab_card), "about-mem", v_mem);
		g_object_set_data(G_OBJECT(ab_card), "about-res", v_res);
		g_object_set_data(G_OBJECT(ab_card), "about-uptime", v_up);
		app->home_about_card = ab_card;
		about_refresh_labels(app, ab_card);
		gtk_box_append(GTK_BOX(grp), ab_card);
		gtk_box_append(GTK_BOX(ab_page), grp);
	}
	gtk_stack_add_named(GTK_STACK(stk), ab_scroll, "about");

	gtk_stack_set_visible_child_name(GTK_STACK(stk), "appearance");
	gtk_box_append(GTK_BOX(content), stk);
	gtk_box_append(GTK_BOX(root), content);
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
	GtkWidget *era_b = gtk_button_new_with_label("󰁮");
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
	GtkWidget *clr_b = gtk_button_new_with_label("󰅖");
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
	gtk_stack_set_transition_duration(GTK_STACK(app->menu_stack), 200);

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
		{ "Super + Ctrl + ← / →", "Super + Ctrl + ← / →", "与左/右侧窗口交换位置", "Swap Window Left / Right" },
		{ "Super + [ / ]", "Super + [ / ]", "并入左/右侧列堆叠或拆出独立列", "Consume / Expel Window Column" },
		{ "Super + 鼠标左键拖动", "Super + Left Drag", "拖拽窗口合并堆叠 / 拆列（蓝框预览）", "Drag Window to Stack / Split" },
		{ "Super + T", "Super + T", "在右侧新开终端", "Open a Terminal" },
		{ "Super + Shift + T", "Super + Shift + T", "在当前窗口内拆分打开终端", "Split & Open Terminal in Place" },
		{ "Super + S / Shift + S", "Super + S / Shift + S", "切换横纵分屏 / 自动嵌套分屏开关", "Toggle Split Dir / Auto Grid Split" },
		{ "Super + Shift + - / +", "Super + Shift + - / +", "调整当前分屏比例", "Adjust Split Ratio" },
		{ "Super + W", "Super + W", "百叶窗展开 / 恢复窗口排列", "Toggle Side Window Stack" },
		{ "Super + PgUp / PgDn", "Super + PgUp / PgDn", "切换上/下一个工作区", "Switch Prev / Next Workspace" },
		{ "Super + Shift + PgUp / PgDn", "Super + Shift + PgUp / PgDn", "移动窗口到上/下一个工作区", "Move Window to Prev / Next Workspace" },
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

/* Reference-aligned notification card styles (notifications, inline reply).
 * Kept in one place so the shared theme CSS above stays untouched. The
 * outer island card already paints the dark rounded surface + border, so the
 * notify page itself is transparent and only lays out grayscale content. */
static void append_ref_card_css(GString *css, const struct bar_app *app,
		const struct m3_palette *m) {
	(void)app;
	(void)m;
	g_string_append(css,
		".ref-notify-page { padding: 14px 22px 8px 22px; background: transparent; }\n"
		".ref-notify-icon-tile { min-width: 44px; min-height: 44px; padding: 0; border-radius: 12px; "
		"background-color: rgba(255,255,255,0.06); box-shadow: inset 0 0 0 1px rgba(255,255,255,0.10); }\n"
		".ref-notify-app { font-size: 10px; font-weight: 700; letter-spacing: 1.1px; line-height: 13px; "
		"color: rgba(255,255,255,0.56); }\n"
		".ref-notify-time { font-size: 9.5px; font-weight: 600; letter-spacing: 0.3px; line-height: 13px; "
		"color: rgba(255,255,255,0.50); }\n"
		".ref-notify-title { font-size: 17px; font-weight: 700; line-height: 19px; "
		"color: rgba(250,250,250,0.98); }\n"
		".ref-notify-body { font-size: 11px; font-weight: 400; line-height: 14px; "
		"color: rgba(255,255,255,0.58); }\n"
		".ref-notify-actions { margin-top: 1px; }\n"
		".ref-notify-reply { margin-top: 4px; }\n"
		".ref-notify-progress { margin-top: 3px; min-height: 2px; }\n"
		"button.ref-notify-chip { background-image: none; background-color: rgba(255,255,255,0.08); "
		"border: none; border-radius: 8px; padding: 2px 9px; min-height: 16px; box-shadow: none; "
		"outline: none; color: rgba(255,255,255,0.84); font-size: 10.5px; font-weight: 600; "
		"transition: background-color 140ms ease; }\n"
		"button.ref-notify-chip:hover { background-color: rgba(255,255,255,0.15); }\n"
		"button.ref-notify-chip:active { background-color: rgba(255,255,255,0.22); }\n"
		"button.ref-notify-chip label { color: rgba(255,255,255,0.84); font-size: 10.5px; "
		"font-weight: 600; line-height: 13px; }\n"
		"button.ref-notify-close { background-image: none; background-color: transparent; border: none; "
		"border-radius: 9999px; min-width: 18px; min-height: 18px; padding: 0; box-shadow: none; "
		"outline: none; color: rgba(255,255,255,0.48); font-size: 11px; font-weight: 600; "
		"transition: background-color 140ms ease, color 140ms ease; }\n"
		"button.ref-notify-close:hover { background-color: rgba(255,255,255,0.10); "
		"color: rgba(255,255,255,0.88); }\n"
		"button.ref-notify-close label { color: inherit; font-size: 11px; line-height: 12px; }\n"
		"entry.ref-notify-entry { background-image: none; background-color: rgba(255,255,255,0.08); "
		"border: 1px solid rgba(255,255,255,0.10); border-radius: 11px; padding: 0 12px; "
		"min-height: 30px; color: rgba(248,248,248,0.98); caret-color: rgba(250,250,250,0.96); "
		"font-size: 12px; box-shadow: none; outline: none; }\n"
		"entry.ref-notify-entry:focus { border-color: rgba(255,255,255,0.30); "
		"background-color: rgba(255,255,255,0.10); }\n"
		"entry.ref-notify-entry placeholder { color: rgba(255,255,255,0.38); }\n"
		"entry.ref-notify-entry selection { background-color: rgba(255,255,255,0.24); color: #ffffff; }\n"
		"button.ref-notify-send { background-image: none; background-color: rgba(246,246,246,0.96); "
		"border: none; border-radius: 11px; padding: 0 14px; min-height: 32px; box-shadow: none; "
		"outline: none; color: #141414; font-size: 11px; font-weight: 700; "
		"transition: background-color 140ms ease; }\n"
		"button.ref-notify-send:hover { background-color: #ffffff; }\n"
		"button.ref-notify-send:active { background-color: rgba(218,218,218,0.96); }\n"
		"button.ref-notify-send label { color: #141414; font-size: 11px; font-weight: 700; }\n"
	);
}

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

	char notch_bg_buf[64];
	int notch_r = 20;
	/* The island capsule renderer is white-on-black in both theme modes. */
	snprintf(notch_bg_buf, sizeof(notch_bg_buf), "%s", "#111111");
	const char *card_bdr = lt ? "rgba(0,0,0,0.10)" : "rgba(255,255,255,0.09)";
	const char *w_bg = lt ? "rgba(255,255,255,0.76)" : "rgba(18,22,30,0.72)";
	const char *w_bdr = lt ? "rgba(255,255,255,0.85)" : "rgba(255,255,255,0.16)";
	const char *pill_hover = lt ? "rgba(0,0,0,0.08)" : "rgba(255,255,255,0.12)";
	const char *notch_fg = lt ? "#181a20" : "#f2f4f8";

	g_string_append_printf(css,
		/* 2. Single Dynamic Island — Floating Capsule + Smooth Depth-Press & Lift */
		"@keyframes notch-jelly { "
		"  0%%   { transform: translateY(0px) scale(1.00); opacity: 1.00; } "
		"  24%%  { transform: translateY(3px) scale(0.86); opacity: 0.88; } "
		"  62%%  { transform: translateY(-4px) scale(1.10); opacity: 1.00; } "
		"  100%% { transform: translateY(0px) scale(1.00); opacity: 1.00; } "
		"}\n"
		"button.sb-notch-pill { "
		"min-width: 0; min-height: 0; margin: 8px 0 0 0; padding: 0; "
		"background-image: none; background-color: %s; "
		"border: none; box-shadow: none; outline: none; "
		"border-radius: %dpx; "
		"color: %s; font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 13.5px; font-weight: 900; letter-spacing: 1.5px; "
		"transition: background-color 200ms ease; }\n"
		"button.sb-notch-pill label { color: %s; font-weight: 900; font-size: 13.5px; letter-spacing: 1.5px; }\n"
		"button.sb-notch-pill:hover { background-image: none; background-color: %s; border: none; box-shadow: none; outline: none; }\n"
		"button.sb-notch-pill.sb-notch-jelly { animation: notch-jelly 780ms cubic-bezier(0.16, 1.0, 0.30, 1.0); }\n"
		"button.sb-notch-pill.sb-notch-minimal { margin: 4px 0 0 0; border-radius: 14px; }\n"
		/* Single Hub Tabs (OLED Monochrome Pill Style) */
		".hub-tabs-bar { border-bottom: 1px solid rgba(255,255,255,0.06); padding-bottom: 8px; }\n"
		"button.hub-tab-btn { background-image: none; background-color: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.06); border-radius: 999px; padding: 6px 13px; min-height: 30px; color: rgba(235,235,242,0.78); font-size: 12.5px; font-weight: 600; transition: background-color 160ms ease, color 160ms ease, transform 160ms ease; }\n"
		"button.hub-tab-btn:hover { background-color: rgba(255,255,255,0.13); color: #ffffff; }\n"
		"button.hub-tab-active { color: #0a0a0d; background-color: #f4f4f8; border-color: #f4f4f8; }\n"
		"/* %s %s %s %s %s %s %s */\n"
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
		notch_bg_buf, notch_r, notch_fg, notch_fg, notch_bg_buf,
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

	/* Reference-style island chrome: floating top-right chips and the
	 * transport row over the media panel. Deliberately greyscale. */
	{
		const char *chip_bg = lt ? "rgba(0,0,0,0.06)" : "rgba(255,255,255,0.08)";
		const char *chip_hover = lt ? "rgba(0,0,0,0.14)" : "rgba(255,255,255,0.16)";
		const char *chip_fg = lt ? "rgba(20,20,20,0.72)" : "rgba(240,240,240,0.72)";
		const char *chip_fg_on = lt ? "#ffffff" : "#0b0b0b";
		const char *chip_on = lt ? "#181818" : "#f2f2f2";
		const char *transport_fg = lt ? "rgba(20,20,20,0.72)" : "rgba(240,240,240,0.76)";
		const char *transport_hover = lt ? "rgba(0,0,0,0.07)" : "rgba(255,255,255,0.08)";
		const char *transport_on = lt ? "#141414" : "#f6f6f6";
		g_string_append_printf(css,
			".ref-chips { background-color: transparent; }\n"
			"button.ref-chip { background-image: none; background-color: %s; border: none; border-radius: 9px; min-width: 28px; min-height: 24px; padding: 0; color: %s; font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 13px; font-weight: 500; box-shadow: none; outline: none; transition: background-color 140ms ease, color 140ms ease; }\n"
			"button.ref-chip:hover { background-color: %s; color: %s; }\n"
			"button.ref-chip-active { background-color: %s; color: %s; }\n"
			"button.ref-chip-active:hover { background-color: %s; color: %s; }\n"
			"button.ref-chip-danger:hover { background-color: rgba(255,255,255,0.24); color: #ffffff; }\n"
			"button.ref-transport-btn { background-image: none; background-color: transparent; border: none; border-radius: 10px; padding: 0; color: %s; font-family: 'JetBrainsMono Nerd Font', monospace; font-size: 20px; font-weight: 500; box-shadow: none; outline: none; transition: background-color 120ms ease, color 120ms ease; }\n"
			"button.ref-transport-btn:hover { background-color: %s; color: %s; }\n"
			"button.ref-transport-primary { font-size: 27px; color: %s; }\n"
			"button.ref-transport-btn.di-chip-active { color: %s; }\n",
			chip_bg, chip_fg, chip_hover, lt ? "rgba(0,0,0,0.92)" : "#ffffff",
			chip_on, chip_fg_on, chip_on, chip_fg_on,
			transport_fg, transport_hover, transport_on, transport_on, transport_on);
		g_string_append(css,
			".di-settings-nav { background-color: rgba(255,255,255,0.035); border-radius: 16px; padding: 10px 8px; }\n"
			".di-settings-card { background-color: rgba(255,255,255,0.045); border: none; border-radius: 16px; padding: 14px 16px; }\n"
			".wifi-dash-card { background-color: rgba(255,255,255,0.048); border: none; border-radius: 16px; padding: 12px 14px; }\n"
			".wifi-net-row { background-color: rgba(255,255,255,0.04); border: none; border-radius: 12px; padding: 9px 14px; margin: 2px 0; transition: background-color 140ms ease; }\n"
			".wifi-net-row:hover { background-color: rgba(255,255,255,0.095); }\n"
			".wifi-net-row-active { background-color: rgba(255,255,255,0.14); }\n");
		/* ---- Reference-style Settings + Connection panels (fixed greyscale) ---- */
		g_string_append(css,
			".stg-root { padding: 0; }\n"
			".stg-sidebar { background-color: rgba(255,255,255,0.032); border-right: 1px solid rgba(255,255,255,0.07); }\n"
			".stg-brand-tile { min-width: 28px; min-height: 28px; border-radius: 9px; background-color: #f2f2f2; }\n"
			".stg-brand-tile label { color: #101010; font-size: 14px; font-weight: 700; }\n"
			".stg-brand-name { font-size: 13.5px; font-weight: 700; color: #f5f5f7; }\n"
			".stg-brand-sub { font-size: 10.5px; color: rgba(255,255,255,0.40); }\n"
			".stg-sep { background-color: rgba(255,255,255,0.07); min-height: 1px; }\n"
			".stg-config-path { font-size: 10px; color: rgba(255,255,255,0.30); }\n"
			"button.stg-nav { background-image: none; background-color: transparent; border: none; border-radius: 9px; padding: 0 10px; min-height: 31px; min-width: 0; box-shadow: none; outline: none; transition: background-color 160ms ease; }\n"
			"button.stg-nav:hover { background-color: rgba(255,255,255,0.08); }\n"
			"button.stg-nav label { color: rgba(255,255,255,0.62); font-size: 13px; font-weight: 500; }\n"
			"button.stg-nav label.stg-nav-ico { font-size: 14px; }\n"
			"button.stg-nav-active { background-color: #f2f2f2; }\n"
			"button.stg-nav-active:hover { background-color: #ffffff; }\n"
			"button.stg-nav-active label { color: #101010; font-weight: 600; }\n"
			"button.stg-nav-active label.stg-nav-ico { color: #101010; }\n"
			"button.stg-back { background-image: none; background-color: transparent; border: none; border-radius: 9px; padding: 0 10px; min-height: 28px; min-width: 0; box-shadow: none; outline: none; }\n"
			"button.stg-back:hover { background-color: rgba(255,255,255,0.08); }\n"
			"button.stg-back label { color: rgba(255,255,255,0.58); font-size: 12px; }\n"
			".stg-title { font-size: 18px; font-weight: 700; color: #f7f7f8; }\n"
			".stg-subtitle { font-size: 11.5px; color: rgba(255,255,255,0.46); }\n"
			"button.stg-close { background-image: none; background-color: rgba(255,255,255,0.08); border: none; border-radius: 9999px; min-width: 30px; min-height: 30px; padding: 0; box-shadow: none; outline: none; transition: background-color 150ms ease; }\n"
			"button.stg-close:hover { background-color: rgba(255,255,255,0.18); }\n"
			"button.stg-close label { color: rgba(255,255,255,0.72); font-size: 13px; }\n"
			".stg-group-label { font-size: 12px; font-weight: 700; color: rgba(255,255,255,0.46); }\n"
			".stg-group-note { font-size: 12.5px; color: rgba(255,255,255,0.36); }\n"
			".stg-row { background-color: rgba(255,255,255,0.052); border-radius: 16px; min-height: 40px; }\n"
			"button.stg-row { background-image: none; border: none; box-shadow: none; padding: 0; min-height: 40px; outline: none; transition: background-color 160ms ease; }\n"
			"button.stg-row:hover { background-color: rgba(255,255,255,0.09); }\n"
			"scrolledwindow.stg-scroll, scrolledwindow.stg-scroll viewport { background: transparent; }\n"
			".stg-row-icon { min-width: 36px; min-height: 36px; border-radius: 11px; background-color: rgba(255,255,255,0.075); }\n"
			".stg-row-icon label { font-size: 16px; color: rgba(255,255,255,0.68); }\n"
			".stg-row-title { font-size: 15px; font-weight: 500; color: rgba(250,250,250,0.96); }\n"
			".stg-row-detail { font-size: 12.5px; color: rgba(255,255,255,0.44); }\n"
			".stg-row-value { font-size: 11.5px; color: rgba(255,255,255,0.34); }\n"
			".stg-chevron { font-size: 16px; color: rgba(255,255,255,0.42); }\n"
			".stg-seg-wrap { background-color: rgba(255,255,255,0.06); border-radius: 13px; padding: 3px; }\n"
			"button.stg-seg { background-image: none; background-color: transparent; border: none; border-radius: 10px; padding: 0 15px; min-height: 30px; min-width: 0; box-shadow: none; outline: none; }\n"
			"button.stg-seg:hover { background-color: rgba(255,255,255,0.08); }\n"
			"button.stg-seg label { color: rgba(255,255,255,0.55); font-size: 12.5px; font-weight: 600; }\n"
			"button.stg-seg-active { background-color: #f2f2f2; }\n"
			"button.stg-seg-active:hover { background-color: #ffffff; }\n"
			"button.stg-seg-active label { color: #101010; }\n"
			"switch.stg-switch { min-width: 48px; min-height: 28px; padding: 3px; background-color: rgba(255,255,255,0.16); }\n"
			"switch.stg-switch:checked { background-color: #f2f2f2; }\n"
			"switch.stg-switch slider, switch.stg-switch:hover slider { min-width: 22px; min-height: 22px; background-color: rgba(255,255,255,0.72); }\n"
			"switch.stg-switch:checked slider { background-color: #101010; }\n"
			".stg-hero { background-color: rgba(255,255,255,0.052); border-radius: 18px; padding: 16px; }\n"
			".stg-hero-title { font-size: 17px; font-weight: 700; color: #f6f6f7; }\n"
			".stg-hero-sub { font-size: 12.5px; color: rgba(255,255,255,0.44); }\n"
			".stg-kv-row { min-height: 24px; }\n"
			".stg-kv-key { font-size: 12.5px; color: rgba(255,255,255,0.42); }\n"
			".stg-kv-val { font-size: 12.5px; font-weight: 500; color: rgba(250,250,250,0.88); }\n"
			".stg-kv-card { background-color: rgba(255,255,255,0.045); border-radius: 16px; padding: 14px 16px; }\n"
			".conn-tabs { background-color: rgba(255,255,255,0.06); border-radius: 13px; padding: 3px; }\n"
			"button.conn-tab { background-image: none; background-color: transparent; border: none; border-radius: 10px; min-height: 30px; min-width: 0; padding: 0 16px; box-shadow: none; outline: none; }\n"
			"button.conn-tab:hover { background-color: rgba(255,255,255,0.08); }\n"
			"button.conn-tab label { color: rgba(255,255,255,0.55); font-size: 12.5px; font-weight: 600; }\n"
			"button.conn-tab-active { background-color: #f2f2f2; }\n"
			"button.conn-tab-active:hover { background-color: #ffffff; }\n"
			"button.conn-tab-active label { color: #101010; }\n"
			"button.conn-net-row { background-image: none; background-color: rgba(255,255,255,0.045); border: 1px solid rgba(255,255,255,0.055); border-radius: 16px; padding: 0; min-height: 60px; box-shadow: none; outline: none; transition: background-color 150ms ease, border-color 150ms ease; }\n"
			"button.conn-net-row:hover { background-color: rgba(255,255,255,0.078); border-color: rgba(255,255,255,0.10); }\n"
			"button.conn-net-row-active { background-color: rgba(255,255,255,0.095); border-color: rgba(255,255,255,0.18); }\n"
			"button.conn-net-row:disabled { opacity: 0.45; }\n"
			".conn-net-icon { min-width: 34px; min-height: 34px; border-radius: 10px; background-color: rgba(255,255,255,0.07); }\n"
			".conn-net-icon label { font-size: 17px; color: rgba(255,255,255,0.72); }\n"
			".conn-net-name { font-size: 14.5px; font-weight: 600; color: rgba(250,250,250,0.96); }\n"
			".conn-net-meta { font-size: 11.5px; color: rgba(255,255,255,0.44); }\n"
			".conn-net-signal { font-size: 17px; color: rgba(255,255,255,0.66); }\n"
			".conn-net-badge { background-color: #f2f2f2; border-radius: 9999px; padding: 2px 9px; }\n"
			".conn-net-badge label { color: #101010; font-size: 10.5px; font-weight: 700; }\n"
			".conn-empty { background-color: rgba(255,255,255,0.022); border: 1px solid rgba(255,255,255,0.055); border-radius: 18px; padding: 28px 20px; }\n"
			".conn-empty-icon { font-size: 34px; color: rgba(255,255,255,0.32); }\n"
			".conn-empty-title { font-size: 15px; font-weight: 600; color: rgba(250,250,250,0.86); }\n"
			".conn-empty-detail { font-size: 12.5px; color: rgba(255,255,255,0.40); }\n"
			".conn-status { font-size: 12px; color: rgba(255,255,255,0.62); }\n"
			".conn-status-err { color: #f4f4f6; }\n"
			".conn-modal-card { background-color: rgba(25,25,27,0.985); border: 1px solid rgba(255,255,255,0.12); border-radius: 22px; padding: 20px; box-shadow: 0 18px 50px rgba(0,0,0,0.55); }\n"
			".conn-modal-title { font-size: 16px; font-weight: 700; color: #f7f7f8; }\n"
			".conn-modal-sub { font-size: 12.5px; color: rgba(255,255,255,0.44); }\n"
			".conn-modal-msg { font-size: 12px; color: #f4f4f6; }\n"
			"entry.stg-entry { background-image: none; background-color: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.12); border-radius: 12px; padding: 0 12px; min-height: 40px; color: #f4f4f6; caret-color: #f4f4f6; font-size: 13px; box-shadow: none; outline: none; }\n"
			"entry.stg-entry:focus { border-color: rgba(255,255,255,0.34); background-color: rgba(255,255,255,0.10); }\n"
			"entry.stg-entry placeholder { color: rgba(255,255,255,0.36); }\n"
			"button.conn-btn-primary { background-image: none; background-color: #f2f2f2; border: none; border-radius: 11px; padding: 0 16px; min-height: 36px; box-shadow: none; outline: none; }\n"
			"button.conn-btn-primary:hover { background-color: #ffffff; }\n"
			"button.conn-btn-primary label { color: #101010; font-size: 12px; font-weight: 700; }\n"
			"button.conn-btn-ghost { background-image: none; background-color: rgba(255,255,255,0.07); border: none; border-radius: 11px; padding: 0 14px; min-height: 36px; box-shadow: none; outline: none; }\n"
			"button.conn-btn-ghost:hover { background-color: rgba(255,255,255,0.14); }\n"
			"button.conn-btn-ghost label { color: rgba(255,255,255,0.72); font-size: 12px; font-weight: 600; }\n"
			"button.conn-icon-btn { background-image: none; background-color: rgba(255,255,255,0.07); border: none; border-radius: 9999px; min-width: 34px; min-height: 34px; padding: 0; box-shadow: none; outline: none; }\n"
			"button.conn-icon-btn:hover { background-color: rgba(255,255,255,0.15); }\n"
			"button.conn-icon-btn label { color: rgba(255,255,255,0.72); font-size: 15px; }\n"
			"button.disp-preset-btn { background-image: none; background-color: rgba(255,255,255,0.055); border: 1px solid rgba(255,255,255,0.07); border-radius: 12px; padding: 8px 12px; color: rgba(255,255,255,0.86); }\n"
			"button.disp-preset-btn:hover { background-color: rgba(255,255,255,0.10); }\n"
			"button.disp-preset-active { border: 2px solid #f2f2f2; background-color: rgba(255,255,255,0.12); }\n"
			".disp-preset-name { font-size: 12px; font-weight: 700; color: rgba(250,250,250,0.94); }\n"
			".disp-preset-dim { font-size: 11px; color: rgba(255,255,255,0.44); font-family: 'JetBrainsMono Nerd Font', monospace; }\n");
		g_string_append(css,
			"scale.stg-scale { min-height: 22px; padding: 4px 0; }\n"
			"scale.stg-scale trough { min-height: 8px; border: none; border-radius: 9999px; background-color: rgba(255,255,255,0.14); }\n"
			"scale.stg-scale highlight { border-radius: 9999px; background-color: #f2f2f2; }\n"
			"scale.stg-scale slider, scale.stg-scale:hover slider { min-width: 16px; min-height: 16px; margin: -4px; border: none; border-radius: 9999px; background-color: #f2f2f2; box-shadow: none; }\n"
			"scrolledwindow.stg-scroll scrollbar slider { min-width: 4px; min-height: 24px; border-radius: 9999px; background-color: rgba(255,255,255,0.18); }\n"
			"scrolledwindow.stg-scroll scrollbar { background-color: transparent; border: none; }\n"
			"scrolledwindow.conn-edge-scroll scrollbar.vertical { margin: 4px 5px 14px 0; }\n");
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

/* --- Dynamic Island Bar Setup (Default & Segmented Pills & Docks removed) --- */
static void on_home_back_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	show_island(app, ISLAND_SINGLE_HUB, app->notch_btn);
}

static void apply_bar_style(struct bar_app *app) {
	if (!app || !app->bar_root) return;
	app->bar_style = 1;
	if (app->bar_left_box) gtk_widget_set_visible(app->bar_left_box, FALSE);
	if (app->bar_right_box) gtk_widget_set_visible(app->bar_right_box, FALSE);
	if (app->clock_btn) gtk_widget_set_visible(app->clock_btn, FALSE);
	if (app->media_btn) gtk_widget_set_visible(app->media_btn, FALSE);
	if (app->wifi_lbl) gtk_widget_set_visible(app->wifi_lbl, FALSE);
	if (app->notch_wrap) gtk_widget_set_visible(app->notch_wrap, !app->island_fs_hidden);
	if (app->notch_btn) gtk_widget_set_visible(app->notch_btn, TRUE);
	if (app->bar_center_box) gtk_widget_set_valign(app->bar_center_box, GTK_ALIGN_START);
	sync_bar_glass_blur(app);
	apply_m3_theme_css_pal(app, &app->m3);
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
	(void)area; (void)cr; (void)w; (void)h; (void)data;
	(void)notch_pill_point;
}

/* Keeps the collapsed pill alive between the one-second status ticks: the
 * spectrum ribbon, cover pulse, timer capsule and pixel-clock rolls all need
 * a real frame clock. Only the pill is redrawn, so idle cost stays near zero. */
static gboolean on_pill_anim_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data) {
	struct bar_app *app = data;
	static gint64 last_us = 0;
	gint64 now_us = clock ? gdk_frame_clock_get_frame_time(clock) : g_get_monotonic_time();
	double dt = (last_us > 0) ? (double)(now_us - last_us) * 1e-6 : (1.0 / 30.0);
	if (dt <= 0.001) dt = 0.001;
	if (dt > 0.05) dt = 0.05;
	last_us = now_us;
	/* While the expanded panel owns the screen the bar's own pill is hidden
	 * (opacity 0), so don't spend a 60fps cairo/Pango redraw on it. It is
	 * redrawn explicitly while closing for the pill crossfade. */
	if (app->island_phase != ANIM_HIDDEN && app->island_phase != ANIM_CLOSING) {
		return G_SOURCE_CONTINUE;
	}
	/* Closing starts with the overlay fully opaque and the pill at opacity 0;
	 * don't paint the (heavy) media pill until the crossfade actually begins. */
	if (app->island_phase == ANIM_CLOSING && app->notch_btn &&
			gtk_widget_get_opacity(app->notch_btn) < 0.01) {
		return G_SOURCE_CONTINUE;
	}

	double tgt_w = (double)di_pill_target_width(app);
	double tgt_h = (double)di_pill_target_height(app);
	double tgt_hover = app->island_minimal_mode ? 0.0 : 1.0;
	double tgt_min_a = app->island_minimal_mode ? 1.0 : 0.0;
	if (app->pill_cur_w < 20.0) app->pill_cur_w = tgt_w;
	if (app->pill_cur_h < 12.0) app->pill_cur_h = tgt_h;

	bool min_fading = (fabs(app->pill_min_clock_a - tgt_min_a) > 0.005);
	bool morphing = (fabs(app->pill_cur_w - tgt_w) > 0.35 ||
		fabs(app->pill_cur_h - tgt_h) > 0.25 ||
		fabs(app->pill_hover_t - tgt_hover) > 0.005 ||
		min_fading ||
		fabs(app->pill_vel_w) > 1.2 || fabs(app->pill_vel_h) > 1.2);
	bool animating = morphing || app->media_playing || app->di_timer_running ||
		app->di_focus_running || app->di_sw_running || app->di_timer_alert;
	if (!animating) return G_SOURCE_CONTINUE;

	if (morphing) {
		bool expanding = (tgt_w > app->pill_cur_w || tgt_h > app->pill_cur_h);
		double pk = expanding ? 128.0 : 165.0;
		double pd = expanding ? 20.8 : 24.0;
		spring_step(&app->pill_cur_w, &app->pill_vel_w, tgt_w, pk, pd, dt);
		spring_step(&app->pill_cur_h, &app->pill_vel_h, tgt_h, pk, pd, dt);
		if (app->pill_cur_w < 64.0) app->pill_cur_w = 64.0;
		if (app->pill_cur_h < 22.0) app->pill_cur_h = 22.0;
		double hk = 1.0 - exp(-dt * (expanding ? 5.8 : 6.8));
		app->pill_hover_t += (tgt_hover - app->pill_hover_t) * hk;
		double mk = 1.0 - exp(-dt * (app->island_minimal_mode ? 9.5 : 8.5));
		app->pill_min_clock_a += (tgt_min_a - app->pill_min_clock_a) * mk;
		if (fabs(app->pill_min_clock_a - tgt_min_a) <= 0.005) {
			app->pill_min_clock_a = tgt_min_a;
		}
		if (fabs(app->pill_cur_w - tgt_w) <= 0.35 && fabs(app->pill_vel_w) <= 1.2) {
			app->pill_cur_w = tgt_w;
			app->pill_vel_w = 0.0;
		}
		if (fabs(app->pill_cur_h - tgt_h) <= 0.25 && fabs(app->pill_vel_h) <= 1.2) {
			app->pill_cur_h = tgt_h;
			app->pill_vel_h = 0.0;
		}
		if (fabs(app->pill_hover_t - tgt_hover) <= 0.005) {
			app->pill_hover_t = tgt_hover;
		}
		int nw = (int)lround(app->pill_cur_w);
		int nh = (int)lround(app->pill_cur_h);
		if (widget) {
			if (gtk_drawing_area_get_content_width(GTK_DRAWING_AREA(widget)) != nw)
				gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(widget), nw);
			if (gtk_drawing_area_get_content_height(GTK_DRAWING_AREA(widget)) != nh)
				gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(widget), nh);
		}
		if (app->island_minimal_mode) {
			if (app->notch_btn) gtk_widget_add_css_class(app->notch_btn, "sb-notch-minimal");
			sync_bar_win_height(app, 34);
		} else {
			if (app->notch_btn) gtk_widget_remove_css_class(app->notch_btn, "sb-notch-minimal");
			sync_bar_win_height(app, 62);
		}
		sync_bar_input_region(app);
	}

	app->di_shimmer_phase += dt * 1.45;
	if (app->di_shimmer_phase > 1000.0) app->di_shimmer_phase -= 1000.0;
	app->di_alert_pulse += dt * 4.5;
	if (app->di_alert_pulse > 1000.0) app->di_alert_pulse -= 1000.0;
	app->eq_phase += dt * 1.4;
	if (app->media_playing && !(app->eq_has_audio && app->eq_proc)) {
		for (int i = 0; i < EQ_BARS; i++) {
			double tgt = 0.22 + 0.58 * fabs(sin(app->eq_phase *
				(1.2 + (i % 5) * 0.25) + i * 0.55));
			double k = clamp_d(dt * ((tgt > app->eq_bars[i]) ? 28.0 : 12.0), 0.0, 1.0);
			app->eq_bars[i] = lerp_d(app->eq_bars[i], tgt, k);
		}
	}
	for (int di = 0; di < 6; di++) {
		if (app->di_clk_roll[di] < 1.0) {
			app->di_clk_roll[di] = fmin(1.0, app->di_clk_roll[di] + dt / 0.56);
		}
	}
	if (widget) gtk_widget_queue_draw(widget);
	return G_SOURCE_CONTINUE;
}

static void island_cancel_leave_timer(struct bar_app *app) {
	if (app->island_leave_timeout) {
		g_source_remove(app->island_leave_timeout);
		app->island_leave_timeout = 0;
	}
}

static gboolean island_leave_timeout_cb(gpointer data) {
	struct bar_app *app = data;
	app->island_leave_timeout = 0;
	if (app->bar_style != 1) return G_SOURCE_REMOVE;
	if (app->island_phase != ANIM_OPEN && app->island_phase != ANIM_OPENING) return G_SOURCE_REMOVE;
	if (app->notch_pointer_inside || app->island_hovering) return G_SOURCE_REMOVE;
	if (app->island_page == ISLAND_PILL_PREVIEW) {
		if (app->di_timer_alert) return G_SOURCE_REMOVE;
		hide_island(app);
		return G_SOURCE_REMOVE;
	}
	if (!app->island_hover_open) return G_SOURCE_REMOVE;
	if (app->island_pinned || !app->island_opened_by_hover) return G_SOURCE_REMOVE;
	if (app->di_meter_drag_idx >= 0) return G_SOURCE_REMOVE;
	hide_island(app);
	return G_SOURCE_REMOVE;
}

static void island_schedule_leave(struct bar_app *app) {
	if (app->bar_style != 1) return;
	if (app->island_leave_timeout) return;
	if (app->island_phase != ANIM_OPEN && app->island_phase != ANIM_OPENING) return;
	if (app->island_page == ISLAND_PILL_PREVIEW) {
		if (app->di_timer_alert) return;
		app->island_leave_timeout = g_timeout_add(150, island_leave_timeout_cb, app);
		return;
	}
	if (!app->island_hover_open) return;
	app->island_leave_timeout = g_timeout_add(90, island_leave_timeout_cb, app);
}

static void on_island_card_enter(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)ctrl; (void)x; (void)y;
	struct bar_app *app = data;
	app->island_hovering = true;
	island_cancel_leave_timer(app);
}

static void on_island_card_leave(GtkEventControllerMotion *ctrl, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	app->island_hovering = false;
	island_schedule_leave(app);
}

static void notch_update_pointer(struct bar_app *app, double x, double y) {
	double ox = 0.0;
	graphene_rect_t b;
	if (app->notch_pill_area && app->notch_btn &&
			gtk_widget_compute_bounds(app->notch_pill_area, app->notch_btn, &b)) {
		ox = (double)b.origin.x;
	}
	app->notch_pointer_x = x - ox;
	app->notch_pointer_y = y;
	app->notch_pointer_inside = true;
}

static void on_notch_pointer_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	notch_update_pointer(app, x, y);
}

static void on_notch_enter(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	app->notch_hovered = true;
	notch_update_pointer(app, x, y);
	island_cancel_leave_timer(app);
	if (app->island_minimal_mode && app->bar_style == 1) {
		/* Lock bar_win at 34px; launch floating 54px preview pill on island_win overlay */
		if (!app->island_fs_hidden &&
				(app->island_phase == ANIM_HIDDEN || app->island_phase == ANIM_CLOSING)) {
			show_island(app, ISLAND_PILL_PREVIEW, GTK_WIDGET(app->notch_btn));
			app->island_opened_by_hover = true;
		}
		return;
	}
	if (app->bar_style == 1 && app->island_hover_open &&
			!app->island_fs_hidden && !app->island_pinned &&
			app->island_phase == ANIM_HIDDEN) {
		show_island(app, ISLAND_SINGLE_HUB, GTK_WIDGET(app->notch_btn));
		app->island_opened_by_hover = true;
	}
}

static void on_notch_leave(GtkEventControllerMotion *ctrl, gpointer data) {
	(void)ctrl;
	struct bar_app *app = data;
	app->notch_hovered = false;
	app->notch_pointer_inside = false;
	if (app->island_minimal_mode && app->notch_pill_area) {
		gtk_widget_queue_draw(app->notch_pill_area);
	}
	island_schedule_leave(app);
}

static void on_notch_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	if (app->bar_style == 1 && app->island_hover_open && !app->island_minimal_mode) {
		/* Reference: in hover mode a left click on the empty pill is inert (unless minimal mode is active). */
		return;
	}
	if (di_pill_compact_mode(app) && app->notch_pointer_inside) {
		double cw = (double)gtk_widget_get_width(app->notch_pill_area);
		if (cw > 40.0 && app->notch_pointer_x >= cw - 90.0) {
			if (app->notch_pointer_x < cw - 60.0) {
				on_media_prev_clicked(NULL, app);
			} else if (app->notch_pointer_x < cw - 30.0) {
				on_media_playpause_clicked(NULL, app);
			} else {
				on_media_next_clicked(NULL, app);
			}
			return;
		}
	}
	gtk_widget_remove_css_class(GTK_WIDGET(btn), "sb-notch-jelly");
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

#define V2_TEXT_CACHE_N 64
struct v2_text_cache_entry {
	char *txt;
	char *font;
	double max_w;
	PangoLayout *pl;
	guint64 stamp;
};
static struct v2_text_cache_entry v2_text_cache[V2_TEXT_CACHE_N];
static guint64 v2_text_cache_tick;

/* Custom-drawn pages call this every frame; shaping each label from scratch
 * was the main cost on text-heavy pages (long titles / CJK lyrics). Keep the
 * PangoLayouts keyed by text + font + ellipsis width and just update them for
 * the current cairo target. */
static PangoLayout *v2_text_layout(cairo_t *cr, const char *txt, const char *font,
		double max_w, int *out_pw, int *out_ph) {
	txt = txt ? txt : "";
	font = font ? font : "";
	int slot = -1, oldest = 0;
	guint64 oldest_stamp = G_MAXUINT64;
	for (int i = 0; i < V2_TEXT_CACHE_N; i++) {
		struct v2_text_cache_entry *e = &v2_text_cache[i];
		if (!e->pl) { oldest = i; oldest_stamp = 0; break; }
		if (fabs(e->max_w - max_w) < 0.01 &&
				strcmp(e->txt, txt) == 0 && strcmp(e->font, font) == 0) {
			slot = i;
			break;
		}
		if (e->stamp < oldest_stamp) { oldest_stamp = e->stamp; oldest = i; }
	}
	if (slot >= 0) {
		struct v2_text_cache_entry *e = &v2_text_cache[slot];
		pango_cairo_update_layout(cr, e->pl);
		e->stamp = ++v2_text_cache_tick;
		pango_layout_get_pixel_size(e->pl, out_pw, out_ph);
		return e->pl;
	}
	struct v2_text_cache_entry *e = &v2_text_cache[oldest];
	if (e->pl) {
		g_object_unref(e->pl);
		g_free(e->txt);
		g_free(e->font);
		memset(e, 0, sizeof(*e));
	}
	PangoLayout *pl = pango_cairo_create_layout(cr);
	PangoFontDescription *fd = pango_font_description_from_string(font);
	pango_layout_set_font_description(pl, fd);
	pango_font_description_free(fd);
	pango_layout_set_text(pl, txt, -1);
	if (max_w > 10.0) {
		pango_layout_set_width(pl, (int)(max_w * PANGO_SCALE));
		pango_layout_set_ellipsize(pl, PANGO_ELLIPSIZE_END);
		pango_layout_set_single_paragraph_mode(pl, TRUE);
	}
	e->txt = g_strdup(txt);
	e->font = g_strdup(font);
	e->max_w = max_w;
	e->pl = pl;
	e->stamp = ++v2_text_cache_tick;
	pango_layout_get_pixel_size(pl, out_pw, out_ph);
	return pl;
}

static void v2_draw_text_ellip(cairo_t *cr, const char *txt, double x, double y, double max_w,
		const char *font, double r, double g, double b, double a, int align) {
	int pw = 0, ph = 0;
	PangoLayout *pl = v2_text_layout(cr, txt, font, max_w, &pw, &ph);
	double dx = x;
	if (align == 1) dx = x - pw * 0.5;
	else if (align == 2) dx = x - pw;
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_move_to(cr, dx, y - ph * 0.5);
	pango_cairo_show_layout(cr, pl);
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
		media_art_paint(cr, app, cx - r, cy - r, r * 2.0, r * 2.0, 2);
	} else {
		const struct m3_palette *m = &app->m3;
		cairo_set_source_rgba(cr, m->primary[0], m->primary[1], m->primary[2], 0.35);
		cairo_paint(cr);
		v2_draw_text(cr, "󰝚", cx, cy, "JetBrainsMono Nerd Font 22",
			m->on_surface[0], m->on_surface[1], m->on_surface[2], 0.85, 1);
	}
	cairo_restore(cr);
}

/* --- Feature 2: Overhauled Dynamic Island Hub (OLED Pixel Clock, BarMeters, Media & Time Tools) --- */

/* 5x7 Pixel-Art Bitmap Font (modeled after quickshell-dynamic-island pixelfont.js) */
struct di_px_glyph {
	gunichar ch;
	int w;
	const char *rows[7];
};

static const struct di_px_glyph DI_PX_FONT[] = {
	{' ', 3, {"000","000","000","000","000","000","000"}},
	{'0', 5, {"01110","10001","10011","10101","11001","10001","01110"}},
	{'1', 5, {"00100","01100","00100","00100","00100","00100","01110"}},
	{'2', 5, {"01110","10001","00001","00110","01000","10000","11111"}},
	{'3', 5, {"11111","00010","00100","00110","00001","10001","01110"}},
	{'4', 5, {"00010","00110","01010","10010","11111","00010","00010"}},
	{'5', 5, {"11111","10000","11110","00001","00001","10001","01110"}},
	{'6', 5, {"00110","01000","10000","11110","10001","10001","01110"}},
	{'7', 5, {"11111","00001","00010","00100","01000","01000","01000"}},
	{'8', 5, {"01110","10001","10001","01110","10001","10001","01110"}},
	{'9', 5, {"01110","10001","10001","01111","00001","00010","01100"}},
	{':', 2, {"00","11","11","00","11","11","00"}},
	{'.', 2, {"00","00","00","00","00","11","11"}},
	{'-', 3, {"000","000","000","111","000","000","000"}},
	{'*', 2, {"00","00","00","11","11","00","00"}},
	{'%', 5, {"00000","11001","11010","00100","01011","10011","00000"}},
	{'/', 5, {"00001","00010","00010","00100","01000","01000","10000"}},
	{'A', 5, {"01110","10001","10001","11111","10001","10001","10001"}},
	{'B', 5, {"11110","10001","10001","11110","10001","10001","11110"}},
	{'C', 5, {"01110","10001","10000","10000","10000","10001","01110"}},
	{'D', 5, {"11100","10010","10001","10001","10001","10010","11100"}},
	{'E', 5, {"11111","10000","10000","11110","10000","10000","11111"}},
	{'F', 5, {"11111","10000","10000","11110","10000","10000","10000"}},
	{'G', 5, {"01110","10001","10000","10111","10001","10001","01111"}},
	{'H', 5, {"10001","10001","10001","11111","10001","10001","10001"}},
	{'I', 5, {"11111","00100","00100","00100","00100","00100","11111"}},
	{'J', 5, {"00111","00010","00010","00010","00010","10010","01100"}},
	{'K', 5, {"10001","10010","10100","11000","10100","10010","10001"}},
	{'L', 5, {"10000","10000","10000","10000","10000","10000","11111"}},
	{'M', 5, {"10001","11011","10101","10101","10001","10001","10001"}},
	{'N', 5, {"10001","11001","11001","10101","10011","10011","10001"}},
	{'O', 5, {"01110","10001","10001","10001","10001","10001","01110"}},
	{'P', 5, {"11110","10001","10001","11110","10000","10000","10000"}},
	{'Q', 5, {"01110","10001","10001","10001","10101","10010","01101"}},
	{'R', 5, {"11110","10001","10001","11110","10100","10010","10001"}},
	{'S', 5, {"01111","10000","10000","01110","00001","00001","11110"}},
	{'T', 5, {"11111","00100","00100","00100","00100","00100","00100"}},
	{'U', 5, {"10001","10001","10001","10001","10001","10001","01110"}},
	{'V', 5, {"10001","10001","10001","10001","10001","01010","00100"}},
	{'W', 5, {"10001","10001","10001","10101","10101","11011","10001"}},
	{'X', 5, {"10001","10001","01010","00100","01010","10001","10001"}},
	{'Y', 5, {"10001","10001","01010","00100","00100","00100","00100"}},
	{'Z', 5, {"11111","00001","00010","00100","01000","10000","11111"}},
	{0x00C7, 5, {"01110","10001","10000","10000","10001","01110","00100"}}, /* Ç */
	{0x011E, 5, {"01010","00000","01110","10000","10111","10001","01110"}}, /* Ğ */
	{0x0130, 5, {"00100","00000","11111","00100","00100","00100","11111"}}, /* İ */
	{0x00D6, 5, {"01010","00000","01110","10001","10001","10001","01110"}}, /* Ö */
	{0x015E, 5, {"01111","10000","01110","00001","11110","00100","01100"}}, /* Ş */
	{0x00DC, 5, {"01010","00000","10001","10001","10001","10001","01110"}}, /* Ü */
	{0x00B7, 2, {"00","00","00","11","11","00","00"}}, /* · */
	{0x00B0, 3, {"111","101","111","000","000","000","000"}}, /* ° */
};

static const struct di_px_glyph *di_find_glyph(gunichar ch) {
	if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
	else if (ch == 0x00E7) ch = 0x00C7; /* ç */
	else if (ch == 0x011F) ch = 0x011E; /* ğ */
	else if (ch == 0x0131) ch = 'I'; /* ı */
	else if (ch == 0x00F6) ch = 0x00D6; /* ö */
	else if (ch == 0x015F) ch = 0x015E; /* ş */
	else if (ch == 0x00FC) ch = 0x00DC; /* ü */
	size_t n = sizeof(DI_PX_FONT) / sizeof(DI_PX_FONT[0]);
	for (size_t i = 0; i < n; i++) {
		if (DI_PX_FONT[i].ch == ch) return &DI_PX_FONT[i];
	}
	return &DI_PX_FONT[0];
}

static double di_px_text_width(const char *s, double cell, double gap, int tracking) {
	if (!s || !s[0]) return 0.0;
	int cols = 0;
	const char *p = s;
	while (*p) {
		gunichar ch = g_utf8_get_char(p);
		p = g_utf8_next_char(p);
		cols += di_find_glyph(ch)->w;
		if (*p) cols += tracking;
	}
	return (cols > 0) ? (cols * cell + (cols - 1) * gap) : 0.0;
}

static void di_draw_px_cell(cairo_t *cr, double x, double y, double cell, double cr_r) {
	cairo_rounded_rect(cr, x, y, cell, cell, cr_r);
	cairo_fill(cr);
}

static void di_draw_px_glyph_roll(cairo_t *cr, double x, double y, gunichar old_ch, gunichar new_ch,
		double roll_t, double cell, double gap, bool draw_dormant,
		double r, double g, double b, double a) {
	const struct di_px_glyph *go = di_find_glyph(old_ch);
	const struct di_px_glyph *gn = di_find_glyph(new_ch);
	double step = cell + gap;
	double gw = gn->w * step - gap;
	double gh = 7.0 * step - gap;
	double rad = fmax(0.8, cell * 0.22);

	/* Dormant LED matrix backdrop */
	if (draw_dormant) {
		cairo_set_source_rgba(cr, 0.125, 0.125, 0.138, 0.92);
		for (int row = 0; row < 7; row++) {
			for (int col = 0; col < gn->w; col++) {
				di_draw_px_cell(cr, x + col * step, y + row * step, cell, rad);
			}
		}
	}

	double t = clamp_d(roll_t, 0.0, 1.0);
	double ease = 1.0 - pow(1.0 - t, 3.0); /* OutCubic vertical roll */
	double total_shift = 8.0 * step;

	cairo_save(cr);
	cairo_rectangle(cr, x - 1.0, y - 1.0, gw + 2.0, gh + 2.0);
	cairo_clip(cr);

	if (t < 0.999 && old_ch != new_ch) {
		/* Outgoing glyph slides up */
		double oy = y - ease * total_shift;
		double oa = a * (1.0 - ease * 0.65);
		cairo_set_source_rgba(cr, r, g, b, oa);
		for (int row = 0; row < 7; row++) {
			for (int col = 0; col < go->w; col++) {
				if (go->rows[row][col] == '1') {
					di_draw_px_cell(cr, x + col * step, oy + row * step, cell, rad);
				}
			}
		}
		/* Incoming glyph rolls in from below */
		double ny = y + (1.0 - ease) * total_shift;
		cairo_set_source_rgba(cr, r, g, b, a);
		for (int row = 0; row < 7; row++) {
			for (int col = 0; col < gn->w; col++) {
				if (gn->rows[row][col] == '1') {
					di_draw_px_cell(cr, x + col * step, ny + row * step, cell, rad);
				}
			}
		}
	} else {
		cairo_set_source_rgba(cr, r, g, b, a);
		for (int row = 0; row < 7; row++) {
			for (int col = 0; col < gn->w; col++) {
				if (gn->rows[row][col] == '1') {
					di_draw_px_cell(cr, x + col * step, y + row * step, cell, rad);
				}
			}
		}
	}
	cairo_restore(cr);
}

static void di_draw_px_text(cairo_t *cr, double x, double y, const char *s,
		double cell, double gap, int tracking, bool draw_dormant,
		double r, double g, double b, double a, int align) {
	if (!s || !s[0]) return;
	double tw = di_px_text_width(s, cell, gap, tracking);
	double cx = x;
	if (align == 1) cx = x - tw * 0.5;
	else if (align == 2) cx = x - tw;
	double step = cell + gap;
	const char *p = s;
	while (*p) {
		gunichar ch = g_utf8_get_char(p);
		p = g_utf8_next_char(p);
		const struct di_px_glyph *gl = di_find_glyph(ch);
		di_draw_px_glyph_roll(cr, cx, y, ch, ch, 1.0, cell, gap, draw_dormant, r, g, b, a);
		cx += (gl->w + tracking) * step;
	}
}

/* --- V100 5x7 LED Dot-Matrix Badge (About page) --- */
static gboolean on_about_v100_badge_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data) {
	struct bar_app *app = data;
	if (!app || !widget || !gtk_widget_get_mapped(widget)) {
		if (app) {
			app->about_v100_sweep = 1.0;
			app->about_v100_tick = 0;
		}
		return G_SOURCE_REMOVE;
	}
	gint64 now_us = clock ? gdk_frame_clock_get_frame_time(clock) : g_get_monotonic_time();
	if (app->about_v100_start_us <= 0) app->about_v100_start_us = now_us;
	double elapsed = (double)(now_us - app->about_v100_start_us) * 1e-6;
	const double dur = 1.35;
	if (elapsed >= dur) {
		app->about_v100_sweep = 1.0;
		app->about_v100_tick = 0;
		gtk_widget_queue_draw(widget);
		return G_SOURCE_REMOVE; /* Zero idle CPU wakeups once sweep settles */
	}
	app->about_v100_sweep = clamp_d(elapsed / dur, 0.0, 1.0);
	gtk_widget_queue_draw(widget);
	return G_SOURCE_CONTINUE;
}

static void about_v100_trigger_sweep(struct bar_app *app) {
	if (!app || !app->about_v100_badge) return;
	app->about_v100_sweep = 0.0;
	app->about_v100_start_us = 0;
	if (app->about_v100_tick == 0) {
		app->about_v100_tick = gtk_widget_add_tick_callback(
			app->about_v100_badge, on_about_v100_badge_tick, app, NULL);
	}
	gtk_widget_queue_draw(app->about_v100_badge);
}

static void on_about_v100_badge_enter(GtkEventControllerMotion *ctrl, double x, double y, gpointer data) {
	(void)ctrl; (void)x; (void)y;
	struct bar_app *app = data;
	if (app && app->about_v100_tick == 0) about_v100_trigger_sweep(app);
}

static void on_about_v100_badge_pressed(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data) {
	(void)gesture; (void)n_press; (void)x; (void)y;
	about_v100_trigger_sweep((struct bar_app *)data);
}

static void on_about_v100_badge_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app || w < 20 || h < 16) return;

	const double rad = 12.0;
	/* Recessed OLED capsule */
	cairo_rounded_rect(cr, 0.5, 0.5, (double)w - 1.0, (double)h - 1.0, rad);
	cairo_set_source_rgba(cr, 0.048, 0.048, 0.056, 0.94);
	cairo_fill(cr);

	/* Subtle border that gently brightens during sweep */
	double t = clamp_d(app->about_v100_sweep, 0.0, 1.0);
	bool sweeping = (t < 0.999);
	double env = sweeping ? sin(t * M_PI) : 0.0;
	cairo_rounded_rect(cr, 0.5, 0.5, (double)w - 1.0, (double)h - 1.0, rad);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.095 + 0.14 * env);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	/* 5x7 dot-matrix "V100" centered inside the capsule */
	const char *label = "V100";
	const double cell = 3.2;
	const double gap = 1.1;
	const int tracking = 1;
	const double step = cell + gap;
	const double cell_r = fmax(0.7, cell * 0.24);
	double tw = di_px_text_width(label, cell, gap, tracking);
	double th = 7.0 * step - gap;
	double x0 = ((double)w - tw) * 0.5;
	double y0 = ((double)h - th) * 0.5;

	/* Diagonal sweep band center (0..1 across badge width + slant) */
	double ease_t = 1.0 - pow(1.0 - t, 2.2);
	double sweep_pos = -0.35 + ease_t * 1.70;

	cairo_save(cr);
	cairo_rounded_rect(cr, 1.0, 1.0, (double)w - 2.0, (double)h - 2.0, rad - 0.5);
	cairo_clip(cr);

	double cx = x0;
	const char *p = label;
	while (*p) {
		gunichar ch = g_utf8_get_char(p);
		p = g_utf8_next_char(p);
		const struct di_px_glyph *gl = di_find_glyph(ch);
		for (int row = 0; row < 7; row++) {
			for (int col = 0; col < gl->w; col++) {
				double dx = cx + col * step;
				double dy = y0 + row * step;
				bool lit = (gl->rows[row][col] == '1');
				double band = 0.0;
				if (sweeping) {
					double u = ((dx - x0) / fmax(1.0, tw)) + ((dy - y0) / fmax(1.0, th)) * 0.28;
					double dist = fabs(u - sweep_pos);
					band = clamp_d(1.0 - dist / 0.24, 0.0, 1.0);
					band = band * band * (3.0 - 2.0 * band);
				}
				if (lit) {
					double br = 0.90 + 0.10 * band;
					double bg = 0.91 + 0.09 * band;
					double bb = 0.94 + 0.06 * band;
					double ba = 0.88 + 0.12 * band;
					if (band > 0.12) {
						cairo_set_source_rgba(cr, 0.95, 0.97, 1.0, 0.22 * band);
						di_draw_px_cell(cr, dx - 1.1, dy - 1.1, cell + 2.2, cell_r + 0.7);
					}
					cairo_set_source_rgba(cr, br, bg, bb, ba);
				} else {
					/* Dormant matrix cells softly wake up as sweep glides across */
					cairo_set_source_rgba(cr, 0.18 + 0.20 * band, 0.18 + 0.22 * band,
						0.21 + 0.24 * band, 0.58 + 0.30 * band);
				}
				di_draw_px_cell(cr, dx, dy, cell, cell_r);
			}
		}
		cx += (gl->w + tracking) * step;
	}
	cairo_restore(cr);
}

/* Rounded album cover helper for Media tab */
static void di_draw_cover_rounded(cairo_t *cr, struct bar_app *app, double x, double y, double sz, double r) {
	cairo_save(cr);
	cairo_rounded_rect(cr, x, y, sz, sz, r);
	cairo_clip(cr);
	if (app->media_art_tex) {
		media_art_paint(cr, app, x, y, sz, sz, 0);
	} else {
		cairo_set_source_rgba(cr, 0.11, 0.11, 0.13, 1.0);
		cairo_paint(cr);
		v2_draw_text(cr, "󰝚", x + sz * 0.5, y + sz * 0.5, "JetBrainsMono Nerd Font 30", 0.55, 0.55, 0.60, 0.9, 1);
	}
	cairo_restore(cr);
	/* Crisp subtle hairline rim */
	cairo_rounded_rect(cr, x + 0.5, y + 0.5, sz - 1.0, sz - 1.0, r);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);
}

/* 3-Column 20-Segment Interactive Vertical BarMeter (VOL / BRT / MIC) */
static void di_apply_meter_value(struct bar_app *app, int idx, double frac, bool force_cmd) {
	int pct = (int)lround(clamp_d(frac, 0.0, 1.0) * 100.0);
	gint64 now_us = g_get_monotonic_time();
	bool send_cmd = force_cmd || (now_us - app->di_meter_last_cmd_us >= 45000LL);
	if (idx == 0) {
		app->cur_vol_pct = pct;
		app->di_meter_tgt[0] = (double)pct / 100.0;
		app->di_meter_val[0] = app->di_meter_tgt[0];
		if (pct > 0 && app->cur_vol_muted) {
			app->cur_vol_muted = false;
			const char *const um[] = {"wpctl", "set-mute", "@DEFAULT_AUDIO_SINK@", "0", NULL};
			run_fire_and_forget(um);
		}
		if (send_cmd) {
			app->di_meter_last_cmd_us = now_us;
			char ps[16];
			snprintf(ps, sizeof(ps), "%d%%", pct);
			const char *const argv[] = {"wpctl", "set-volume", "-l", "1.5", "@DEFAULT_AUDIO_SINK@", ps, NULL};
			run_fire_and_forget(argv);
			if (app->vol_lbl) gtk_label_set_text(GTK_LABEL(app->vol_lbl), ps);
		}
	} else if (idx == 1) {
		app->cur_brt_pct = pct;
		app->di_meter_tgt[1] = (double)pct / 100.0;
		app->di_meter_val[1] = app->di_meter_tgt[1];
		if (send_cmd) {
			app->di_meter_last_cmd_us = now_us;
			char ps[16];
			snprintf(ps, sizeof(ps), "%d%%", pct < 5 ? 5 : pct);
			const char *const argv[] = {"brightnessctl", "set", ps, NULL};
			run_fire_and_forget(argv);
		}
	} else if (idx == 2) {
		app->cur_mic_pct = pct;
		app->di_meter_tgt[2] = (double)pct / 100.0;
		app->di_meter_val[2] = app->di_meter_tgt[2];
		if (pct > 0 && app->cur_mic_muted) {
			app->cur_mic_muted = false;
			const char *const um[] = {"wpctl", "set-mute", "@DEFAULT_AUDIO_SOURCE@", "0", NULL};
			run_fire_and_forget(um);
		}
		if (send_cmd) {
			app->di_meter_last_cmd_us = now_us;
			char ps[16];
			snprintf(ps, sizeof(ps), "%d%%", pct);
			const char *const argv[] = {"wpctl", "set-volume", "-l", "1.5", "@DEFAULT_AUDIO_SOURCE@", ps, NULL};
			run_fire_and_forget(argv);
		}
	}
	if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static void di_draw_barmeters(cairo_t *cr, struct bar_app *app, double rx, double ry, double rw, double rh) {
	app->di_meter_rx = rx;
	app->di_meter_ry = ry;
	app->di_meter_rw = rw;
	app->di_meter_rh = rh;

	/* Dark rounded meter card, as in the reference's right-hand rail. */
	cairo_rounded_rect(cr, rx, ry, rw, rh, 20.0);
	cairo_set_source_rgba(cr, 0.045, 0.045, 0.045, 0.96);
	cairo_fill(cr);
	cairo_rounded_rect(cr, rx + 0.5, ry + 0.5, rw - 1.0, rh - 1.0, 20.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	const char *lbls[3] = {
		"VOL", "BRT", "MIC"
	};
	const char *icons_on[3]  = { "󰕾", "󰃠", "󰍬" };
	const char *icons_off[3] = { "󰝟", "󰃠", "󰍭" };
	bool muted[3] = { app->cur_vol_muted, false, app->cur_mic_muted };

	double pad_x = 18.0;
	double col_w = (rw - pad_x * 2.0) / 3.0;
	double bar_w = 28.0;
	double bar_top = ry + 30.0;
	double bar_h = 156.0;
	double bar_bot = bar_top + bar_h;
	const int segs = 20;
	double seg_gap = 3.0;
	double seg_h = (bar_h - (segs - 1) * seg_gap) / (double)segs;
	double shim = 0.5 + 0.5 * sin(app->di_shimmer_phase * 2.2);

	for (int c = 0; c < 3; c++) {
		double cx = rx + pad_x + col_w * (c + 0.5);
		double bx = cx - bar_w * 0.5;
		bool is_drag = (app->di_meter_drag_idx == c);
		v2_draw_text(cr, lbls[c], cx, ry + 17.0, "JetBrainsMono Nerd Font Bold 7.5",
			is_drag ? 0.96 : 0.58, is_drag ? 0.96 : 0.58, is_drag ? 0.96 : 0.58, 0.95, 1);

		double val = muted[c] ? 0.0 : clamp_d(app->di_meter_val[c], 0.0, 1.0);
		int lit = (int)lround(val * segs);
		if (val > 0.01 && lit < 1) lit = 1;

		for (int s = 0; s < segs; s++) {
			/* s=0 is bottom, s=segs-1 is top */
			double sy = bar_bot - (s + 1) * seg_h - s * seg_gap;
			bool on = (s < lit);
			bool is_lead = on && (s == lit - 1);
			cairo_rounded_rect(cr, bx, sy, bar_w, seg_h, fmin(2.5, seg_h * 0.45));
			if (on) {
				double lum = is_lead ? (0.84 + 0.16 * shim) : 0.94;
				double alpha = is_lead ? (0.78 + 0.22 * shim) : 0.96;
				if (is_drag) {
					cairo_set_source_rgba(cr, 0.98, 0.98, 0.98, 1.0);
				} else {
					cairo_set_source_rgba(cr, lum, lum, lum, alpha);
				}
			} else {
				if (c == 2 && app->mic_active && !app->cur_mic_muted) {
					/* Live mic: breathe the dark segments instead of using a
					 * colour accent. */
					double a = 0.16 + 0.07 * (0.5 + 0.5 * sin(app->di_shimmer_phase * 1.6));
					cairo_set_source_rgba(cr, a, a, a, 0.95);
				} else {
					cairo_set_source_rgba(cr, 0.16, 0.16, 0.16, 0.95);
				}
			}
			cairo_fill(cr);
		}

		/* Bottom mute/toggle icon button */
		double iy = ry + 220.0;
		v2_draw_text(cr, muted[c] ? icons_off[c] : icons_on[c], cx, iy,
			"JetBrainsMono Nerd Font 12.5",
			muted[c] ? 0.46 : 0.86, muted[c] ? 0.46 : 0.86,
			muted[c] ? 0.46 : 0.86, 0.96, 1);
	}
}

static bool di_meter_handle_point(struct bar_app *app, double x, double y, bool is_press) {
	double rx = app->di_meter_rx, ry = app->di_meter_ry;
	double rw = app->di_meter_rw, rh = app->di_meter_rh;
	if (rw < 40.0 || rh < 40.0) return false;
	if (is_press) {
		if (x < rx || x > rx + rw || y < ry || y > ry + rh) return false;
		double pad_x = 18.0;
		double col_w = (rw - pad_x * 2.0) / 3.0;
		int col = (int)((x - (rx + pad_x)) / col_w);
		if (col < 0) col = 0;
		if (col > 2) col = 2;
		/* Bottom icon click -> toggle mute / brightness cycle */
		if (y >= ry + 204.0) {
			app->di_meter_drag_idx = -1;
			if (col == 0) {
				on_audio_mute_clicked(NULL, app);
			} else if (col == 1) {
				int nxt = (app->cur_brt_pct > 75) ? 50 : (app->cur_brt_pct > 30 ? 20 : 100);
				di_apply_meter_value(app, 1, (double)nxt / 100.0, true);
			} else {
				app->cur_mic_muted = !app->cur_mic_muted;
				const char *const argv[] = {"wpctl", "set-mute", "@DEFAULT_AUDIO_SOURCE@", "toggle", NULL};
				run_fire_and_forget(argv);
			}
			if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
			if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
			return true;
		}
		app->di_meter_drag_idx = col;
	}
	if (app->di_meter_drag_idx >= 0 && app->di_meter_drag_idx <= 2) {
		double bar_top = ry + 30.0;
		double bar_bot = ry + 186.0;
		double frac = clamp_d((bar_bot - y) / fmax(1.0, bar_bot - bar_top), 0.0, 1.0);
		di_apply_meter_value(app, app->di_meter_drag_idx, frac, is_press);
		return true;
	}
	return false;
}

static void on_di_meter_drag_begin(GtkGestureDrag *g, double sx, double sy, gpointer data) {
	(void)g;
	struct bar_app *app = data;
	if (app->media_panel_mode == 1) {
		app->di_meter_drag_idx = -1;
		di_mixer_press(app, sx, sy);
		return;
	}
	if (app->media_panel_mode == 0 && di_media_seek_press(app, sx, sy)) {
		app->di_meter_drag_idx = -1;
		return;
	}
	if (app->media_panel_mode != 0) return;
	app->di_meter_drag_idx = -1;
	di_meter_handle_point(app, sx, sy, true);
}

static void on_di_meter_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer data) {
	struct bar_app *app = data;
	if (app->media_panel_mode == 1) {
		double sx = 0.0, sy = 0.0;
		gtk_gesture_drag_get_start_point(g, &sx, &sy);
		(void)sy;
		di_mixer_drag(app, sx + ox);
		return;
	}
	if (app->media_seek_drag) {
		double sx = 0.0, sy = 0.0;
		gtk_gesture_drag_get_start_point(g, &sx, &sy);
		(void)sy;
		di_media_seek_update(app, sx + ox);
		return;
	}
	if (app->media_panel_mode != 0) return;
	if (app->di_meter_drag_idx < 0) return;
	double sx = 0.0, sy = 0.0;
	gtk_gesture_drag_get_start_point(g, &sx, &sy);
	di_meter_handle_point(app, sx + ox, sy + oy, false);
}

static void on_di_meter_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer data) {
	(void)ox;
	struct bar_app *app = data;
	if (app->media_panel_mode == 1) {
		di_mixer_drag_end(app);
		return;
	}
	if (app->media_panel_mode != 0) return;
	if (app->media_seek_drag) {
		double sx = 0.0, sy = 0.0;
		gtk_gesture_drag_get_start_point(g, &sx, &sy);
		(void)sy;
		di_media_seek_release(app, sx + ox);
		return;
	}
	if (app->di_meter_drag_idx >= 0) {
		double sx = 0.0, sy = 0.0;
		gtk_gesture_drag_get_start_point(g, &sx, &sy);
		double bar_top = app->di_meter_ry + 30.0;
		double bar_bot = app->di_meter_ry + 186.0;
		double frac = clamp_d((bar_bot - (sy + oy)) / fmax(1.0, bar_bot - bar_top), 0.0, 1.0);
		di_apply_meter_value(app, app->di_meter_drag_idx, frac, true);
	}
	app->di_meter_drag_idx = -1;
	if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
}

static bool di_pill_is_minimal_compact(const struct bar_app *app) {
	return app && app->bar_style == 1 && app->island_minimal_mode;
}

static void send_bar_inset_ipc(struct bar_app *app, int target_h) {
	if (!app) return;
	if (target_h < 28) target_h = 28;
	char cmd[48];
	snprintf(cmd, sizeof(cmd), "BAR_INSET %d\n", target_h);
	ipc_send(app, cmd);
}

static void sync_bar_win_height(struct bar_app *app, int target_h) {
	if (!app || !app->bar_win) return;
	if (target_h < 28) target_h = 28;
	if (app->bar_cur_h == target_h) return;
	app->bar_cur_h = target_h;
	int bw = gtk_widget_get_width(app->bar_win);
	if (bw < 640) bw = (app->out_w > 640) ? app->out_w : 1260;
	gtk_widget_set_size_request(app->bar_win, -1, target_h);
	gtk_window_set_default_size(GTK_WINDOW(app->bar_win), bw, target_h);
	gtk_widget_queue_resize(app->bar_win);
	send_bar_inset_ipc(app, target_h);
}

static void sync_bar_input_region(struct bar_app *app) {
	if (!app || !app->bar_win || app->bar_style != 1) return;
	int bw = gtk_widget_get_width(app->bar_win);
	if (bw < 64) bw = (app->out_w > 64) ? app->out_w : 1260;
	int pw = (app->pill_cur_w > 40.0) ? (int)lround(app->pill_cur_w) : di_pill_target_width(app);
	int ph = (app->pill_cur_h > 16.0) ? (int)lround(app->pill_cur_h) : di_pill_target_height(app);
	int top_m = di_pill_is_minimal_compact(app) ? 4 : 8;
	int px = (bw - pw) / 2;
	int py = top_m;
	if (app->notch_btn && gtk_widget_get_visible(app->notch_btn)) {
		graphene_rect_t b;
		if (gtk_widget_compute_bounds(app->notch_btn, app->bar_win, &b) &&
				b.size.width > 20.0f && b.size.height > 12.0f) {
			px = (int)floor((double)b.origin.x);
			py = (int)floor((double)b.origin.y);
			pw = (int)ceil((double)b.size.width);
			ph = (int)ceil((double)b.size.height);
		}
	}
	/* Small 2px cushion around the capsule; rest of the top bar passes clicks through */
	update_surface_input_rect(app->bar_win, px - 2, (py > 2) ? (py - 2) : 0, pw + 4, ph + 4);
}

static void on_hub_pin_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	app->island_minimal_mode = !app->island_minimal_mode;
	app->island_pinned = app->island_minimal_mode;
	sync_hub_global_tabs(app, app->island_page);
	ref_chip_set_active(app->hub_pin_chip, app->island_minimal_mode);
	if (app->island_minimal_mode) {
		/* Collapse smoothly into a sleek time-only single capsule pill with fade-in clock */
		if (app->notch_btn) gtk_widget_add_css_class(app->notch_btn, "sb-notch-minimal");
		sync_bar_win_height(app, 34);
		send_bar_inset_ipc(app, 34);
		hide_island(app);
	} else {
		if (app->notch_btn) gtk_widget_remove_css_class(app->notch_btn, "sb-notch-minimal");
		sync_bar_win_height(app, 62);
		send_bar_inset_ipc(app, 62);
	}
	sync_bar_input_region(app);
	if (app->notch_pill_area) {
		gtk_widget_queue_draw(app->notch_pill_area);
	}
}

static void on_hub_close_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	hide_island(app);
}

/* Reference: right-clicking the open island closes it. Only the hub itself
 * (cards have their own dismiss/answer paths). */
static void on_island_right_click(GtkGestureClick *gesture, int n_press,
		double x, double y, gpointer data) {
	(void)gesture; (void)n_press; (void)x; (void)y;
	struct bar_app *app = data;
	if (!app) return;
	if (app->island_page == ISLAND_SINGLE_HUB || app->island_page == ISLAND_PILL_PREVIEW) hide_island(app);
}

static bool di_pill_compact_mode(const struct bar_app *app) {
	return app && app->bar_style == 1 && !app->island_hover_open &&
		app->island_compact_controls && app->media_available && app->media_track_str[0];
}

/* Reference-like collapsed widths. Kept in one place so the bar pill, the
 * morphing overlay's start rect and the collapse target always agree. */
static int di_pill_preview_width(const struct bar_app *app) {
	if (!app) return 340;
	if (di_pill_compact_mode(app)) return 430;
	if (app->di_timer_alert) return 270;
	if (app->di_timer_running || app->di_focus_running) return 280;
	if (app->media_available && app->media_track_str[0]) return 540;
	return 340;
}

static int di_pill_target_width(const struct bar_app *app) {
	if (!app) return 340;
	if (app->island_minimal_mode) return 102;
	return di_pill_preview_width(app);
}

static int di_pill_target_height(const struct bar_app *app) {
	if (!app) return 54;
	if (app->island_minimal_mode) return 28;
	return 54;
}

/* ==========================================================================
 * Collapsed pill (收起态胶囊) — grayscale redesign modelled on the reference
 * quickshell-dynamic-island compactLayer. The button CSS paints the capsule
 * background; this renderer only draws the spectrum bed, the content row and
 * the grayscale alert pulse on top of it.
 *
 * Geometry (the drawing area is the pill content area; designed for h = 54,
 * tolerates h = 34 by shrinking cover/clock and dropping the date strip):
 *   - Media regular (media present, not compact, no timer):
 *       centred row: [28x28 cover r9, pulse ring while playing]
 *         [14px semibold title, ellipsized at 210px] [1x24 sep]
 *         [5x7 pixel clock HH:MM, cell 2 gap 1] [1x24 sep]
 *         [battery icon + pct] [mic] [camera] (+2.5px underline when active)
 *       A 48-bar mirrored CAVA ribbon (base .03 + amp*.27*.66, floor 2, bars
 *       capped at 5px wide, peak h-24, Gaussian-centred so only the middle
 *       ~160px is prominent and the ends fade to a quiet baseline) sits
 *       behind the row while playing.
 *   - Idle (no media): centred [pixel clock HH:MM, cell 2.2 gap 1, over a
 *       small date strip] [1x24 sep] [battery] [mic] [camera].
 *   - Compact player (di_pill_compact_mode()):
 *       cover x=16 (28x28 r9); title from x=56, max width w-150;
 *       transport buttons centred at w-74 (prev), w-46 (play, 30x30 white
 *       rounded-10 disc with a dark glyph), w-18 (next);
 *       bottom progress line x 18..w-18, y = h-6, 2px high (track .14, fill .92).
 *       on_notch_clicked hit zones: [w-90,w-60) prev, [w-60,w-30) play/pause,
 *       [w-30,w) next.  (Buttons and hit zones never overlap the title.)
 *   - Timer / focus: grayscale time capsule (r10, h28, light gray fill and
 *       stroke, timer/focus icon + pixel countdown cell 2 gap 1 + draining
 *       bottom progress line) occupying the clock position. Media cover/title
 *       are kept only when the pill is wide enough; capsule + indicators are
 *       the last things dropped.
 *   - Alert (di_timer_alert): the whole capsule pulses in grayscale (rounded
 *       to the CSS radius, no red) and a centred badge shows a bell plus
 *       "时间到!" / "TIME'S UP!".
 *   - Pinned: a small 2.4px dot in the left cap when there is room.
 *
 * Colour rule: every value is neutral gray (r == g == b). No green, red,
 * yellow or blue accents anywhere — battery, timer, mic and camera included.
 * ========================================================================== */

#define DI_PILL_INK 0.965
#define DI_PILL_ICON_OFF 0.52
#define DI_PILL_LINE_A 0.20
#define DI_PILL_TRACK_A 0.14
#define DI_PILL_DATE 0.56
#define DI_PILL_IDLE_CELL 2.2
#define DI_PILL_IDLE_GAP 1.0
#define DI_PILL_DATE_CELL 1.0
#define DI_PILL_DATE_GAP 0.6
#define DI_PILL_ICON_SLOT 17.0
#define DI_PILL_ICON_GAP 9.0
#define DI_PILL_BAT_W 9.0
#define DI_PILL_BAT_GAP 5.0
#define DI_PILL_TITLE_FONT "Bricolage Grotesque SemiBold 10.5"  /* ~14px */
#define DI_PILL_TITLE_FONT_SM "Bricolage Grotesque SemiBold 9.5" /* ~12.6px at h=34 */
#define DI_PILL_PCT_FONT "JetBrainsMono Nerd Font 10.5"
#define DI_PILL_ALERT_FONT "Bricolage Grotesque Bold 11.5"  /* ~15px */
#define DI_PILL_ALERT_FONT_SM "Bricolage Grotesque Bold 10"

/* ---- small text helpers ------------------------------------------------- */

/* Natural width of a single line of Pango text (layout advance width). */
#define PILL_WIDTH_CACHE_N 32
struct pill_width_entry {
	char *font;
	char *txt;
	double w;
	guint64 stamp;
};
static struct pill_width_entry pill_width_cache[PILL_WIDTH_CACHE_N];
static guint64 pill_width_tick;

static double di_pill_text_width(const char *font, const char *txt) {
	if (!font || !txt || !txt[0]) return 0.0;
	int oldest = 0;
	guint64 oldest_stamp = G_MAXUINT64;
	for (int i = 0; i < PILL_WIDTH_CACHE_N; i++) {
		struct pill_width_entry *e = &pill_width_cache[i];
		if (!e->txt) { oldest = i; oldest_stamp = 0; break; }
		if (strcmp(e->font, font) == 0 && strcmp(e->txt, txt) == 0) {
			e->stamp = ++pill_width_tick;
			return e->w;
		}
		if (e->stamp < oldest_stamp) { oldest_stamp = e->stamp; oldest = i; }
	}
	cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 8, 8);
	cairo_t *cr = cairo_create(surf);
	PangoLayout *pl = pango_cairo_create_layout(cr);
	PangoFontDescription *fd = pango_font_description_from_string(font);
	pango_layout_set_font_description(pl, fd);
	pango_layout_set_text(pl, txt, -1);
	int pw = 0, ph = 0;
	pango_layout_get_pixel_size(pl, &pw, &ph);
	pango_font_description_free(fd);
	g_object_unref(pl);
	cairo_destroy(cr);
	cairo_surface_destroy(surf);
	struct pill_width_entry *e = &pill_width_cache[oldest];
	g_free(e->font);
	g_free(e->txt);
	e->font = g_strdup(font);
	e->txt = g_strdup(txt);
	e->w = (double)pw;
	e->stamp = ++pill_width_tick;
	return (double)pw;
}

/* Draw one line of text optically centred on cy using the Pango ink box
 * (Noto CJK's tall line box would otherwise push text ~3px low). x is the
 * left edge (align 0), centre (align 1) or right edge (align 2). max_w > 10
 * enables Pango ellipsis. Returns the drawn ink width. */
#define PILL_TEXT_CACHE_N 24
struct pill_text_entry {
	char *txt;
	char *font;
	double max_w;
	PangoLayout *pl;
	int ink_x, ink_y, ink_w, ink_h;
	guint64 stamp;
};
static struct pill_text_entry pill_text_cache[PILL_TEXT_CACHE_N];
static guint64 pill_text_tick;

static double di_pill_draw_text(cairo_t *cr, const char *txt, double x, double cy,
		double max_w, const char *font, double r, double g, double b, double a, int align) {
	if (!txt || !txt[0]) return 0.0;
	int slot = -1, oldest = 0;
	guint64 oldest_stamp = G_MAXUINT64;
	for (int i = 0; i < PILL_TEXT_CACHE_N; i++) {
		struct pill_text_entry *e = &pill_text_cache[i];
		if (!e->pl) { oldest = i; oldest_stamp = 0; break; }
		if (fabs(e->max_w - max_w) < 0.01 && strcmp(e->txt, txt) == 0 &&
				strcmp(e->font, font) == 0) {
			slot = i;
			break;
		}
		if (e->stamp < oldest_stamp) { oldest_stamp = e->stamp; oldest = i; }
	}
	struct pill_text_entry *e = (slot >= 0) ? &pill_text_cache[slot] : &pill_text_cache[oldest];
	if (slot >= 0) {
		pango_cairo_update_layout(cr, e->pl);
		e->stamp = ++pill_text_tick;
	} else {
		if (e->pl) {
			g_object_unref(e->pl);
			g_free(e->txt);
			g_free(e->font);
			memset(e, 0, sizeof(*e));
		}
		PangoLayout *pl = pango_cairo_create_layout(cr);
		PangoFontDescription *fd = pango_font_description_from_string(font);
		pango_layout_set_font_description(pl, fd);
		pango_font_description_free(fd);
		pango_layout_set_text(pl, txt, -1);
		if (max_w > 10.0) {
			pango_layout_set_width(pl, (int)(max_w * PANGO_SCALE));
			pango_layout_set_ellipsize(pl, PANGO_ELLIPSIZE_END);
			pango_layout_set_single_paragraph_mode(pl, TRUE);
		}
		PangoRectangle ink;
		pango_layout_get_pixel_extents(pl, &ink, NULL);
		e->txt = g_strdup(txt);
		e->font = g_strdup(font);
		e->max_w = max_w;
		e->pl = pl;
		e->ink_x = ink.x; e->ink_y = ink.y; e->ink_w = ink.width; e->ink_h = ink.height;
		e->stamp = ++pill_text_tick;
	}
	double dx = x - (double)e->ink_x;
	if (align == 1) dx = x - (double)e->ink_x - (double)e->ink_w * 0.5;
	else if (align == 2) dx = x - (double)e->ink_x - (double)e->ink_w;
	double dy = cy - (double)e->ink_y - (double)e->ink_h * 0.5;
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_move_to(cr, dx, dy);
	pango_cairo_show_layout(cr, e->pl);
	return (double)e->ink_w;
}

/* ---- self-drawn grayscale icons (no emoji / no colour) ------------------ */

/* Upright battery glyph, 9x13 body + 4x2.6 nub, filled from the bottom.
 * Charging draws a small bolt cut into the fill; low battery stays gray. */
static void di_pill_draw_battery_icon(cairo_t *cr, double x, double cy, int pct, bool charging) {
	const double w = DI_PILL_BAT_W, h = 13.0;
	double top = cy - h * 0.5;
	double p = clamp_d((double)pct / 100.0, 0.0, 1.0);
	double a = (pct < 20) ? 0.74 : 0.95;
	cairo_rounded_rect(cr, x + 2.5, top - 2.6, 4.0, 2.8, 1.0);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, a * 0.90);
	cairo_fill(cr);
	cairo_rounded_rect(cr, x + 0.7, top + 0.7, w - 1.4, h - 1.4, 2.2);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, a * 0.90);
	cairo_set_line_width(cr, 1.3);
	cairo_stroke(cr);
	if (p > 0.01) {
		double ih = (h - 4.4) * p;
		cairo_rounded_rect(cr, x + 2.2, top + h - 2.2 - ih, w - 4.4, ih, 1.0);
		cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, a);
		cairo_fill(cr);
	}
	if (charging) {
		double bx = x + 4.5, by = cy;
		cairo_new_path(cr);
		cairo_move_to(cr, bx + 1.3, by - 4.2);
		cairo_line_to(cr, bx - 2.0, by + 0.3);
		cairo_line_to(cr, bx - 0.2, by + 0.3);
		cairo_line_to(cr, bx - 1.3, by + 4.2);
		cairo_line_to(cr, bx + 2.0, by - 0.4);
		cairo_line_to(cr, bx + 0.2, by - 0.4);
		cairo_close_path(cr);
		if (p > 0.42) cairo_set_source_rgba(cr, 0.09, 0.09, 0.10, 0.98);
		else cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.98);
		cairo_fill(cr);
	}
}

/* Microphone line-art glyph: capsule + U holder + stem/base (~10x14.4). */
static void di_pill_draw_mic_icon(cairo_t *cr, double cx, double cy, bool active) {
	double a = active ? 0.96 : DI_PILL_ICON_OFF;
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, a);
	cairo_rounded_rect(cr, cx - 2.7, cy - 7.2, 5.4, 8.6, 2.7);
	cairo_fill(cr);
	cairo_new_path(cr);
	cairo_set_line_width(cr, 1.45);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_arc(cr, cx, cy + 0.2, 5.0, 0.0, M_PI);
	cairo_stroke(cr);
	cairo_move_to(cr, cx, cy + 5.2);
	cairo_line_to(cr, cx, cy + 7.2);
	cairo_stroke(cr);
	cairo_move_to(cr, cx - 2.8, cy + 7.2);
	cairo_line_to(cr, cx + 2.8, cy + 7.2);
	cairo_stroke(cr);
}

/* Camera line-art glyph: body + viewfinder hump + lens ring/pupil (~14.8x12.4). */
static void di_pill_draw_cam_icon(cairo_t *cr, double cx, double cy, bool active) {
	double a = active ? 0.96 : DI_PILL_ICON_OFF;
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, a);
	cairo_set_line_width(cr, 1.45);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_rounded_rect(cr, cx - 7.4, cy - 4.0, 14.8, 10.4, 2.6);
	cairo_stroke(cr);
	cairo_new_path(cr);
	cairo_move_to(cr, cx - 3.2, cy - 4.0);
	cairo_line_to(cr, cx - 2.3, cy - 6.0);
	cairo_line_to(cr, cx + 2.3, cy - 6.0);
	cairo_line_to(cr, cx + 3.2, cy - 4.0);
	cairo_stroke(cr);
	cairo_arc(cr, cx, cy + 1.2, 3.1, 0.0, 2.0 * M_PI);
	cairo_stroke(cr);
	cairo_arc(cr, cx, cy + 1.2, 1.15, 0.0, 2.0 * M_PI);
	cairo_fill(cr);
}

/* Status underline under mic/camera: 14px gray highlight when active, a quiet
 * 4px stub when idle (the reference uses green here; grayscale only here). */
static void di_pill_draw_status_underline(cairo_t *cr, double cx, double cy, bool active, double top_off) {
	double w = active ? 14.0 : 4.0;
	double h = 2.5;
	cairo_rounded_rect(cr, cx - w * 0.5, cy + top_off, w, h, h * 0.5);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, active ? 0.88 : 0.26);
	cairo_fill(cr);
}

/* Pinned indicator dot in the left cap. */
static void di_pill_draw_pin_dot(cairo_t *cr, double x, double cy) {
	cairo_arc(cr, x, cy, 2.4, 0.0, 2.0 * M_PI);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.72);
	cairo_fill(cr);
}

/* 1px vertical separator (24px tall at h=54, 16px at h=34). */
static void di_pill_draw_sep(cairo_t *cr, double x, double cy, double height) {
	cairo_rounded_rect(cr, x, cy - height * 0.5, 1.0, height, 0.5);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, DI_PILL_LINE_A);
	cairo_fill(cr);
}

/* 5x7 pixel clock HH:MM at (x, cy - height/2). Returns width. */
static double di_pill_draw_clock(cairo_t *cr, double x, double cy, const char *tstr,
		double cell, double gap) {
	double tw = di_px_text_width(tstr, cell, gap, 1);
	double th = 7.0 * cell + 6.0 * gap;
	di_draw_px_text(cr, x, cy - th * 0.5, tstr, cell, gap, 1, false,
		DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.97, 0);
	return tw;
}

/* Rounded album cover with a pulsing outline ring while playing. The ring is
 * the reference's 1.1s OutCubic pulse: it expands from 0.86x to 1.26x of the
 * cover+8 footprint while fading from .45 to 0. */
static void di_pill_draw_cover(cairo_t *cr, struct bar_app *app, double x, double cy,
		double sz, double r, bool playing, double tsec) {
	if (playing) {
		double p = fmod(tsec / 1.1, 1.0);
		if (p < 0.0) p += 1.0;
		double ease = 1.0 - pow(1.0 - p, 3.0);
		double rr = (sz + 8.0) * 0.5 * (0.86 + 0.40 * ease);
		double ra = (1.0 - ease) * 0.45;
		if (ra > 0.012) {
			cairo_arc(cr, x + sz * 0.5, cy, rr, 0.0, 2.0 * M_PI);
			cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, ra);
			cairo_set_line_width(cr, 1.0);
			cairo_stroke(cr);
		}
	}
	if (app->media_art_tex) {
		di_draw_cover_rounded(cr, app, x, cy - sz * 0.5, sz, r);
		return;
	}
	/* Art not loaded yet: a quiet rounded placeholder with the reference's
	 * music-note glyph (the shared di_draw_cover_rounded fallback draws a
	 * 32pt note that overflows a 28px pill thumbnail). */
	double y = cy - sz * 0.5;
	cairo_rounded_rect(cr, x, y, sz, sz, r);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.065);
	cairo_fill(cr);
	cairo_rounded_rect(cr, x + 0.5, y + 0.5, sz - 1.0, sz - 1.0, r);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.13);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);
	di_pill_draw_text(cr, "󰎈", x + sz * 0.5, cy, 0.0,
		"JetBrainsMono Nerd Font 11", DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.62, 1);
}

/* 48-bar mirrored ribbon across the whole capsule, behind the content. Bass
 * (eq band 0) meets in the middle, treble sits at the edges. Low contrast:
 * alpha = .03 + amp * .27; floor 2px; peak scales with the pill height.
 * Uses app->eq_bars when cava is live, otherwise a time-based synthetic wave. */
static void di_pill_draw_spectrum(cairo_t *cr, struct bar_app *app, int w, int h, double tsec) {
	if (!app || !app->media_playing || w < 40 || h < 20) return;
	const int bars = 48;
	const double mx = 8.0, floor_h = 2.0;
	double span = (double)w - 2.0 * mx;
	if (span < 40.0) return;
	/* 48 bars spread across the full capsule. The bar width is capped at 5px
	 * so the ribbon stays delicate instead of turning into 48 fat pills; the
	 * pitch then absorbs the rest of the span. */
	double bw = fmin(5.0, (span - (double)(bars - 1) * 2.0) / (double)bars);
	if (bw < 1.0) bw = 1.0;
	double pitch = (span - bw) / (double)(bars - 1);
	/* The reference's ribbon lives in the top band of the pill, above the
	 * clock row, so it never sits behind the pixel digits. Peak ≈ 16px at
	 * h=54 keeps the tallest bar below the pixels' top edge (see the +4
	 * content offset for the playing state in di_pill_draw_regular). */
	double peak = fmax(6.0, (double)h - 38.0);
	double cy = (h < 44) ? 6.0 : (double)h * 0.24;
	/* When cava is live, eq_target is refreshed by the reader even while the
	 * pill is collapsed (eq_bars is only smoothed by the hub's media tick, which
	 * does not run here); otherwise fall back to a time-based synthetic wave. */
	/* Live cava only counts when it is actually carrying signal: silent output
	 * sits at the 0.14 floor, and the reference switches to its synthetic wave
	 * below 0.16 too (same gate as on_media_eq_tick in the hub). */
	bool live = app->eq_has_audio && app->eq_proc != NULL;
	double max_tgt = 0.0;
	for (int i = 0; i < EQ_BARS; i++)
		if (app->eq_target[i] > max_tgt) max_tgt = app->eq_target[i];
	live = live && max_tgt > 0.16;
	int half = bars / 2;
	/* Gaussian window: sigma = 0.17 * bars keeps roughly the middle 150-170px
	 * of a 540px pill clearly visible (the reference's short ribbon). */
	double wcenter = (double)(bars - 1) * 0.5;
	double wsigma = 0.17 * (double)bars;
	for (int i = 0; i < bars; i++) {
		int band = (i < half) ? (half - 1 - i) : (i - half);
		double amp;
		if (live) {
			int idx = (band * (EQ_BARS - 1)) / (half - 1);
			amp = clamp_d(app->eq_target[idx], 0.0, 1.0);
		} else {
			/* No usable cava frame: use the smoothed wave on_pill_anim_tick
			 * feeds into eq_bars when available, else a time-based synthetic
			 * so the ribbon still breathes on any redraw cadence. */
			double eb = clamp_d(app->eq_bars[band], 0.0, 1.0);
			double fb = 0.10 + 0.62 * fabs(sin(tsec * 2.2 + (double)band * 0.62));
			amp = (eb > 0.18) ? eb : fb;
		}
		/* Centre-weighted envelope: a short ribbon in the middle of the pill
		 * (the reference's "sound field"), with the two ends dropping to a
		 * quiet base-.03 baseline instead of a full-width barcode. */
		double dd = ((double)i - wcenter) / wsigma;
		amp *= 0.10 + 0.90 * exp(-dd * dd);
		double bh = floor_h + amp * peak;
		double x = mx + (double)i * pitch;
		double a = 0.03 + amp * 0.27 * 0.66;
		cairo_rounded_rect(cr, x, cy - bh * 0.5, bw, bh, bw * 0.5);
		cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, a);
		cairo_fill(cr);
	}
}

/* ---- indicator group (battery + microphone + camera) -------------------- */

static double di_pill_battery_width(const struct bar_app *app) {
	if (!app || app->battery_pct < 0) return 0.0;
	/* Reserve the widest reading so the pill width does not jitter as the
	 * percentage changes (JetBrains Mono digits are tabular). */
	return DI_PILL_BAT_W + DI_PILL_BAT_GAP + di_pill_text_width(DI_PILL_PCT_FONT, "100%");
}

static double di_pill_icons_width(const struct bar_app *app) {
	(void)app;
	return DI_PILL_ICON_SLOT * 2.0 + DI_PILL_ICON_GAP;
}

static double di_pill_indicator_width(const struct bar_app *app) {
	double w = di_pill_icons_width(app);
	double bat = di_pill_battery_width(app);
	if (bat > 0.0) w += bat + 12.0;
	return w;
}

/* Battery icon + percentage, right-aligned at right_x. Gray at every level
 * (a low battery dims instead of turning red). */
static void di_pill_draw_battery_group(cairo_t *cr, struct bar_app *app, double right_x, double cy) {
	if (!app || app->battery_pct < 0) return;
	int pct = clamp_int(app->battery_pct, 0, 100);
	char buf[16];
	snprintf(buf, sizeof(buf), "%d%%", pct);
	double tw = di_pill_text_width(DI_PILL_PCT_FONT, buf);
	double text_a = (pct < 20) ? 0.62 : 0.94;
	di_pill_draw_text(cr, buf, right_x, cy, 0.0, DI_PILL_PCT_FONT,
		DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, text_a, 2);
	double icon_x = right_x - tw - DI_PILL_BAT_GAP - DI_PILL_BAT_W;
	di_pill_draw_battery_icon(cr, icon_x, cy, pct, app->battery_charging);
}

/* Microphone and camera glyphs plus their underlines, right-aligned at
 * right_x. Icons are always present (inactive ones are dim); underlines are
 * 2.5px tall at cy+16.25 (cy+11.5 for the 34px fallback). */
static void di_pill_draw_icons_group(cairo_t *cr, struct bar_app *app, double right_x, double cy) {
	bool small = (cy < 22.0); /* h = 34 fallback keeps the underline inside */
	double cam_cx = right_x - DI_PILL_ICON_SLOT * 0.5;
	double mic_cx = right_x - DI_PILL_ICON_SLOT - DI_PILL_ICON_GAP - DI_PILL_ICON_SLOT * 0.5;
	double lift = small ? 11.5 : 16.25;
	di_pill_draw_cam_icon(cr, cam_cx, cy, app->camera_active);
	di_pill_draw_mic_icon(cr, mic_cx, cy, app->mic_active);
	di_pill_draw_status_underline(cr, mic_cx, cy, app->mic_active, lift);
	di_pill_draw_status_underline(cr, cam_cx, cy, app->camera_active, lift);
}

/* Full indicator group (battery on the left, mic/camera on the right),
 * right-aligned at right_x. Total width == di_pill_indicator_width(app). */
static void di_pill_draw_indicators(cairo_t *cr, struct bar_app *app, double right_x, double cy) {
	if (!app) return;
	double icons_w = di_pill_icons_width(app);
	double bat_w = di_pill_battery_width(app);
	di_pill_draw_icons_group(cr, app, right_x, cy);
	if (bat_w > 0.0)
		di_pill_draw_battery_group(cr, app, right_x - icons_w - 12.0, cy);
}

/* ---- timer / focus capsule --------------------------------------------- */

static void di_pill_capsule_format(double rem, char *buf, size_t n) {
	int secs = (int)ceil(fmax(0.0, rem));
	if (secs < 0) secs = 0;
	int mm = secs / 60, ss = secs % 60;
	if (mm > 99) mm = 99;
	snprintf(buf, n, "%02d:%02d", mm, ss);
}

static double di_pill_capsule_width(const char *txt) {
	/* 9px pad + 12px icon + 6px gap + countdown (cell 2 gap 1) + 9px pad */
	return 9.0 + 12.0 + 6.0 + di_px_text_width(txt, 2.0, 1.0, 1) + 9.0;
}

/* Small grayscale icon for the capsule: clock (timer) or target (focus). */
static void di_pill_draw_time_icon(cairo_t *cr, double cx, double cy, bool focus, double alpha) {
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, alpha);
	cairo_set_line_width(cr, 1.5);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	if (focus) {
		cairo_arc(cr, cx, cy, 5.6, 0.0, 2.0 * M_PI);
		cairo_stroke(cr);
		cairo_arc(cr, cx, cy, 2.7, 0.0, 2.0 * M_PI);
		cairo_stroke(cr);
		cairo_arc(cr, cx, cy, 1.0, 0.0, 2.0 * M_PI);
		cairo_fill(cr);
	} else {
		cairo_arc(cr, cx, cy, 5.6, 0.0, 2.0 * M_PI);
		cairo_stroke(cr);
		cairo_move_to(cr, cx, cy);
		cairo_line_to(cr, cx, cy - 3.2);
		cairo_stroke(cr);
		cairo_move_to(cr, cx, cy);
		cairo_line_to(cr, cx + 2.6, cy + 1.4);
		cairo_stroke(cr);
		cairo_arc(cr, cx, cy, 1.0, 0.0, 2.0 * M_PI);
		cairo_fill(cr);
	}
}

/* Grayscale time capsule, 28px tall, radius 10: icon + pixel countdown +
 * draining progress line along the bottom edge. Urgent (<=10s) pulses its
 * stroke in gray instead of turning red. */
static void di_pill_draw_capsule(cairo_t *cr, struct bar_app *app, double x, double cy,
		double rem, bool focus, double tsec) {
	char buf[32];
	di_pill_capsule_format(rem, buf, sizeof(buf));
	double w = di_pill_capsule_width(buf);
	double h = 28.0;
	double y = cy - h * 0.5;
	bool urgent = (rem > 0.0 && rem <= 10.0);
	double pulse = 0.5 + 0.5 * sin(tsec * 4.5);
	double fill_a = urgent ? (0.13 + 0.07 * pulse) : 0.11;
	double border_a = urgent ? (0.40 + 0.42 * pulse) : 0.34;
	cairo_rounded_rect(cr, x, y, w, h, 10.0);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, fill_a);
	cairo_fill(cr);
	cairo_rounded_rect(cr, x + 0.6, y + 0.6, w - 1.2, h - 1.2, 9.4);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, border_a);
	cairo_set_line_width(cr, 1.2);
	cairo_stroke(cr);
	di_pill_draw_time_icon(cr, x + 9.0 + 6.0, cy - 1.0, focus, 0.92);
	di_draw_px_text(cr, x + 9.0 + 12.0 + 6.0, cy - 12.0, buf, 2.0, 1.0, 1, false,
		DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.97, 0);
	/* Drain line: fills as time elapses (reference: 1 - rem/total). */
	double total = focus ? app->di_focus_total_sec : app->di_timer_total_sec;
	double prog = (total > 0.1) ? clamp_d(1.0 - rem / total, 0.0, 1.0) : 0.0;
	double px = x + 6.0, pw = w - 12.0, py = y + h - 4.5, ph = 2.0;
	cairo_rounded_rect(cr, px, py, pw, ph, 1.0);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.14);
	cairo_fill(cr);
	if (prog > 0.004) {
		cairo_rounded_rect(cr, px, py, pw * prog, ph, 1.0);
		cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.88);
		cairo_fill(cr);
	}
}

/* ---- alert badge icon --------------------------------------------------- */

static void di_pill_draw_bell_icon(cairo_t *cr, double cx, double cy, double alpha) {
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.98 * alpha);
	cairo_set_line_width(cr, 1.55);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_move_to(cr, cx - 5.8, cy + 3.9);
	cairo_line_to(cr, cx - 4.8, cy + 2.2);
	cairo_arc(cr, cx, cy + 0.6, 4.8, M_PI, 2.0 * M_PI);
	cairo_line_to(cr, cx + 4.8, cy + 2.2);
	cairo_line_to(cr, cx + 5.8, cy + 3.9);
	cairo_close_path(cr);
	cairo_stroke(cr);
	cairo_arc(cr, cx, cy + 4.7, 1.75, 0.0, M_PI);
	cairo_stroke(cr);
	cairo_arc(cr, cx, cy - 5.9, 1.1, 0.0, 2.0 * M_PI);
	cairo_fill(cr);
}

/* ---- row layout (regular media, idle clock, timer) ---------------------- */

enum di_pill_kind {
	DI_PILL_K_COVER = 0,
	DI_PILL_K_TITLE,
	DI_PILL_K_SEP,
	DI_PILL_K_CLOCK,
	DI_PILL_K_IDLE,     /* pixel clock + optional date strip */
	DI_PILL_K_CAPSULE,  /* timer / focus time capsule */
	DI_PILL_K_INDICATORS,
};

struct di_pill_item {
	int kind;
	double w;
	double gap;  /* gap before this item (0 for the first) */
	double alt;  /* IDLE: clock-only width used when the date strip is dropped */
};

struct di_pill_ctx {
	struct bar_app *app;
	double w, h, cy;   /* cy = main content row (cover/title/clock/battery) */
	double ind_cy;     /* cy = microphone/camera row (stays on the pill axis) */
	bool short_h;
	const char *tstr;
	const char *title_font;
	const char *date_px;
	double cover_sz, cover_r;
	double clock_cell, clock_gap;
	double sep_h;
	double tsec;
	/* time capsule */
	double cap_rem;
	bool cap_focus;
};

static double di_pill_row_width(const struct di_pill_item *it, int n) {
	double t = 0.0;
	for (int i = 0; i < n; i++) t += it[i].gap + it[i].w;
	return t;
}

static int di_pill_drop_kind(struct di_pill_item *it, int n, int kind) {
	int out = 0;
	for (int i = 0; i < n; i++) {
		if (it[i].kind == kind) continue;
		it[out] = it[i];
		if (out == 0) it[out].gap = 0.0;
		out++;
	}
	return out;
}

/* Shrink the title, then drop the date strip, then drop whole pieces in the
 * caller's priority order until the row fits in avail pixels. */
static int di_pill_fit(struct di_pill_item *it, int n, double avail, const int *drops, int ndrops) {
	if (di_pill_row_width(it, n) > avail) {
		for (int i = 0; i < n; i++) {
			if (it[i].kind != DI_PILL_K_TITLE) continue;
			double room = avail - (di_pill_row_width(it, n) - it[i].w);
			if (room >= 48.0) it[i].w = room;
			break;
		}
	}
	if (di_pill_row_width(it, n) > avail) {
		for (int i = 0; i < n; i++) {
			if (it[i].kind != DI_PILL_K_IDLE) continue;
			if (it[i].alt > 0.0 && it[i].alt < it[i].w) {
				it[i].w = it[i].alt;
				it[i].alt = 0.0;
			}
			break;
		}
	}
	for (int d = 0; d < ndrops && di_pill_row_width(it, n) > avail; d++) {
		n = di_pill_drop_kind(it, n, drops[d]);
		/* A lone cover without its title reads as a stray thumbnail, so they
		 * leave together. */
		if (drops[d] == DI_PILL_K_TITLE) {
			bool has_title = false, has_cover = false;
			for (int i = 0; i < n; i++) {
				if (it[i].kind == DI_PILL_K_TITLE) has_title = true;
				if (it[i].kind == DI_PILL_K_COVER) has_cover = true;
			}
			if (!has_title && has_cover) n = di_pill_drop_kind(it, n, DI_PILL_K_COVER);
		}
	}
	return n;
}

/* Pixel clock with optional date strip underneath, centred inside w. */
static void di_pill_draw_idle_block(cairo_t *cr, const struct di_pill_ctx *c, double x, double w, bool with_date) {
	double cy = c->cy;
	double clock_h = 7.0 * DI_PILL_IDLE_CELL + 6.0 * DI_PILL_IDLE_GAP;
	double date_h = 7.0 * DI_PILL_DATE_CELL + 6.0 * DI_PILL_DATE_GAP;
	bool has_date = with_date && c->date_px && c->date_px[0];
	double vgap = 4.0;
	double total_h = clock_h + (has_date ? vgap + date_h : 0.0);
	double top = cy - total_h * 0.5;
	di_draw_px_text(cr, x + w * 0.5, top, c->tstr, DI_PILL_IDLE_CELL, DI_PILL_IDLE_GAP, 1, false,
		DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.98, 1);
	if (has_date) {
		di_draw_px_text(cr, x + w * 0.5, top + clock_h + vgap, c->date_px,
			DI_PILL_DATE_CELL, DI_PILL_DATE_GAP, 1, false,
			DI_PILL_DATE, DI_PILL_DATE, DI_PILL_DATE, 0.95, 1);
	}
}

static void di_pill_draw_row(cairo_t *cr, const struct di_pill_ctx *c,
		const struct di_pill_item *it, int n, double left) {
	struct bar_app *app = c->app;
	double x = left;
	for (int i = 0; i < n; i++) {
		x += it[i].gap;
		switch (it[i].kind) {
		case DI_PILL_K_COVER:
			di_pill_draw_cover(cr, app, x, c->cy, c->cover_sz, c->cover_r,
				app->media_playing, c->tsec);
			break;
		case DI_PILL_K_TITLE:
			di_pill_draw_text(cr, app->media_track_str, x, c->cy, it[i].w, c->title_font,
				DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.97, 0);
			break;
		case DI_PILL_K_SEP:
			di_pill_draw_sep(cr, x, c->cy, c->sep_h);
			break;
		case DI_PILL_K_CLOCK:
			di_pill_draw_clock(cr, x, c->cy, c->tstr, c->clock_cell, c->clock_gap);
			break;
		case DI_PILL_K_IDLE:
			di_pill_draw_idle_block(cr, c, x, it[i].w, it[i].alt > 0.0);
			break;
		case DI_PILL_K_CAPSULE:
			di_pill_draw_capsule(cr, app, x, c->cy, c->cap_rem, c->cap_focus, c->tsec);
			break;
		case DI_PILL_K_INDICATORS:
			di_pill_draw_indicators(cr, app, x + it[i].w, c->ind_cy);
			break;
		}
		x += it[i].w;
	}
}

/* Date strip text: dash-style "DAY * DD MON YYYY", English or Turkish
 * (Turkish when LANG/LC_ALL starts with "tr"), rendered with the 5x7 font. */
static void di_pill_date_text(const struct tm *tm_n, char *buf, size_t n) {
	static const char *const days_en[7] = {
		"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"
	};
	static const char *const mons_en[12] = {
		"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
	};
	static const char *const days_tr[7] = {
		"PAZAR", "PAZARTESİ", "SALI", "ÇARŞAMBA", "PERŞEMBE", "CUMA", "CUMARTESİ"
	};
	static const char *const mons_tr[12] = {
		"OCA", "ŞUB", "MAR", "NİS", "MAY", "HAZ", "TEM", "AĞU", "EYL", "EKİ", "KAS", "ARA"
	};
	const char *loc = getenv("LC_ALL");
	if (!loc || !loc[0]) loc = getenv("LANG");
	bool tr_locale = loc && g_ascii_strncasecmp(loc, "tr", 2) == 0;
	int wd = (tm_n->tm_wday >= 0 && tm_n->tm_wday < 7) ? tm_n->tm_wday : 0;
	int mo = (tm_n->tm_mon >= 0 && tm_n->tm_mon < 12) ? tm_n->tm_mon : 0;
	/* The compact pill keeps the date strip to "DAY * DD MON" (no year) so it
	 * stays readable at the 340px idle width, matching the reference's
	 * compact clock which also omits the year. */
	snprintf(buf, n, "%s * %02d %s",
		tr_locale ? days_tr[wd] : days_en[wd],
		tm_n->tm_mday,
		tr_locale ? mons_tr[mo] : mons_en[mo]);
}

/* ---- mode renderers ----------------------------------------------------- */

static void di_pill_draw_ws_dots(cairo_t *cr, const struct bar_app *app,
		double start_x, double cy, double max_x) {
	if (!app) return;
	int n_ws = clamp_int(app->num_workspaces, 1, MAX_WORKSPACES);
	if (n_ws < 1) return;
	double gap = 4.5;
	double dot_d = 4.6;
	double act_w = 11.0;
	double need_w = (n_ws - 1) * (dot_d + gap) + act_w;
	if (start_x + need_w > max_x - 8.0) return;

	double x = start_x;
	for (int i = 0; i < n_ws; i++) {
		bool is_act = (i == app->active_ws);
		bool is_occ = ((app->occupied_mask & (1u << i)) != 0);
		double dw = is_act ? act_w : dot_d;
		double dh = is_act ? 4.8 : dot_d;
		double r = dh * 0.5;
		cairo_rounded_rect(cr, x, cy - dh * 0.5, dw, dh, r);
		if (is_act) {
			cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.96);
		} else if (is_occ) {
			cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.48);
		} else {
			cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.20);
		}
		cairo_fill(cr);
		x += dw + gap;
	}
}

/* Media regular / idle: one centred row of pieces. */
static void di_pill_draw_regular(cairo_t *cr, struct bar_app *app, int w, int h,
		const struct tm *tm_n, const char *tstr, double tsec) {
	bool short_h = (h < 44);
	double W = (double)w, cy = (double)h * 0.5;
	struct di_pill_ctx c;
	memset(&c, 0, sizeof(c));
	c.app = app;
	c.w = W;
	c.h = (double)h;
	c.cy = cy;
	c.short_h = short_h;
	c.tstr = tstr;
	c.title_font = short_h ? DI_PILL_TITLE_FONT_SM : DI_PILL_TITLE_FONT;
	c.cover_sz = short_h ? 24.0 : 28.0;
	c.cover_r = short_h ? 7.5 : 9.0;
	c.clock_cell = short_h ? 1.55 : 2.0;
	c.clock_gap = short_h ? 0.8 : 1.0;
	c.sep_h = short_h ? 16.0 : 24.0;
	c.tsec = tsec;

	char date_px[80];
	date_px[0] = '\0';
	if (!short_h) di_pill_date_text(tm_n, date_px, sizeof(date_px));
	c.date_px = date_px;

	bool media = app->media_available && app->media_track_str[0];
	/* Reference: while playing, the content row sits 4px below the pill axis
	 * (the ribbon takes the top band); paused/idle rows are centred. The
	 * mic/camera row and its underlines stay on the pill axis. */
	c.ind_cy = cy;
	c.cy = (media && app->media_playing && !short_h) ? (cy + 4.0) : cy;
	double gap = short_h ? 10.0 : 14.0;
	double ind_w = di_pill_indicator_width(app);
	struct di_pill_item it[8];
	int n = 0;
	if (media) {
		double tnat = di_pill_text_width(c.title_font, app->media_track_str);
		it[n++] = (struct di_pill_item){DI_PILL_K_COVER, c.cover_sz, 0.0, 0.0};
		it[n++] = (struct di_pill_item){DI_PILL_K_TITLE, fmin(tnat, 210.0), gap, 0.0};
		it[n++] = (struct di_pill_item){DI_PILL_K_SEP, 1.0, gap, 0.0};
		it[n++] = (struct di_pill_item){DI_PILL_K_CLOCK,
			di_px_text_width(tstr, c.clock_cell, c.clock_gap, 1), gap, 0.0};
		it[n++] = (struct di_pill_item){DI_PILL_K_SEP, 1.0, gap, 0.0};
		it[n++] = (struct di_pill_item){DI_PILL_K_INDICATORS, ind_w, gap, 0.0};
	} else {
		double cw = di_px_text_width(tstr, DI_PILL_IDLE_CELL, DI_PILL_IDLE_GAP, 1);
		double dw = date_px[0] ? di_px_text_width(date_px, DI_PILL_DATE_CELL, DI_PILL_DATE_GAP, 1) : 0.0;
		it[n++] = (struct di_pill_item){DI_PILL_K_IDLE, fmax(cw, dw), 0.0, cw};
		it[n++] = (struct di_pill_item){DI_PILL_K_SEP, 1.0, gap, 0.0};
		it[n++] = (struct di_pill_item){DI_PILL_K_INDICATORS, ind_w, gap, 0.0};
	}
	double side = short_h ? 10.0 : 16.0;
	double avail = W - 2.0 * side;
	static const int drops[] = {
		DI_PILL_K_TITLE, DI_PILL_K_COVER, DI_PILL_K_SEP,
		DI_PILL_K_CLOCK, DI_PILL_K_INDICATORS, DI_PILL_K_IDLE
	};
	n = di_pill_fit(it, n, avail, drops, (int)(sizeof(drops) / sizeof(drops[0])));
	double total = di_pill_row_width(it, n);
	double left = (W - total) * 0.5;
	if (left < 4.0) left = 4.0;
	di_pill_draw_row(cr, &c, it, n, left);
	if (app->island_pinned && left >= 24.0) di_pill_draw_pin_dot(cr, 11.0, cy);
	if (!short_h) {
		double ws_x = app->island_pinned ? 22.0 : 16.0;
		di_pill_draw_ws_dots(cr, app, ws_x, cy, left);
	}
}

/* Timer / focus: capsule replaces the clock slot. Media cover/title are kept
 * while the pill is wide enough; capsule + indicators win when space is tight. */
static void di_pill_draw_timer(cairo_t *cr, struct bar_app *app, int w, int h,
		const char *tstr, double tsec) {
	bool short_h = (h < 44);
	double W = (double)w, cy = (double)h * 0.5;
	struct di_pill_ctx c;
	memset(&c, 0, sizeof(c));
	c.app = app;
	c.w = W;
	c.h = (double)h;
	c.cy = cy;
	c.ind_cy = cy;
	c.short_h = short_h;
	c.tstr = tstr;
	c.title_font = short_h ? DI_PILL_TITLE_FONT_SM : DI_PILL_TITLE_FONT;
	c.cover_sz = short_h ? 24.0 : 28.0;
	c.cover_r = short_h ? 7.5 : 9.0;
	c.clock_cell = short_h ? 1.55 : 2.0;
	c.clock_gap = short_h ? 0.8 : 1.0;
	c.sep_h = short_h ? 16.0 : 24.0;
	c.tsec = tsec;

	bool focus = !app->di_timer_running && app->di_focus_running;
	double rem = focus ? app->di_focus_rem_sec : app->di_timer_rem_sec;
	c.cap_rem = rem;
	c.cap_focus = focus;

	char cbuf[32];
	di_pill_capsule_format(rem, cbuf, sizeof(cbuf));
	double cap_w = di_pill_capsule_width(cbuf);

	bool media = app->media_available && app->media_track_str[0];
	double gap = short_h ? 10.0 : 14.0;
	double ind_w = di_pill_indicator_width(app);
	struct di_pill_item it[8];
	int n = 0;
	if (media) {
		double tnat = di_pill_text_width(c.title_font, app->media_track_str);
		it[n++] = (struct di_pill_item){DI_PILL_K_COVER, c.cover_sz, 0.0, 0.0};
		it[n++] = (struct di_pill_item){DI_PILL_K_TITLE, fmin(tnat, 210.0), gap, 0.0};
	}
	it[n++] = (struct di_pill_item){DI_PILL_K_CAPSULE, cap_w, (n > 0) ? gap : 0.0, 0.0};
	it[n++] = (struct di_pill_item){DI_PILL_K_INDICATORS, ind_w, gap, 0.0};

	double side = short_h ? 10.0 : 14.0;
	double avail = W - 2.0 * side;
	static const int drops[] = {
		DI_PILL_K_TITLE, DI_PILL_K_COVER, DI_PILL_K_INDICATORS
	};
	n = di_pill_fit(it, n, avail, drops, (int)(sizeof(drops) / sizeof(drops[0])));
	double total = di_pill_row_width(it, n);
	double left = (W - total) * 0.5;
	if (left < 4.0) left = 4.0;
	di_pill_draw_row(cr, &c, it, n, left);
	if (app->island_pinned && left >= 24.0) di_pill_draw_pin_dot(cr, 11.0, cy);
	if (!short_h) {
		double ws_x = app->island_pinned ? 22.0 : 16.0;
		di_pill_draw_ws_dots(cr, app, ws_x, cy, left);
	}
}

/* Compact player: cover + title + prev/play/next + bottom progress line.
 * Click zones (on_notch_clicked): [w-90,w-60) prev, [w-60,w-30) play/pause,
 * [w-30,w) next. */
static void di_pill_draw_compact(cairo_t *cr, struct bar_app *app, int w, int h, double tsec) {
	double W = (double)w, H = (double)h;
	bool small = (h < 44);
	double cy = H * 0.5 - (small ? 2.5 : 1.0); /* lift so the bottom line breathes */
	double cover_sz = small ? 22.0 : 28.0;
	double cover_r = small ? 7.0 : 9.0;
	double left = small ? 12.0 : 16.0;
	const char *font = small ? DI_PILL_TITLE_FONT_SM : DI_PILL_TITLE_FONT;

	/* Cover and title. Title max = w - 28 - 14 - 84 - 24 = w - 150; with the
	 * cover at x=16 the title starts at 56 and ends at most at w-94, i.e. 4px
	 * clear of the prev hit zone at w-90. */
	di_pill_draw_cover(cr, app, left, cy, cover_sz, cover_r, app->media_playing, tsec);
	double title_x = left + cover_sz + (small ? 9.0 : 12.0);
	double title_max = W - 150.0;
	if (title_max > 10.0)
		di_pill_draw_text(cr, app->media_track_str, title_x, cy, title_max, font,
			DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.97, 0);

	/* Transport controls: prev centre w-74, play centre w-46 (30x30 white
	 * rounded-10 disc), next centre w-18. */
	double prev_cx = W - 74.0, play_cx = W - 46.0, next_cx = W - 18.0;
	double s = small ? 0.86 : 1.0;
	double disc = 30.0 * s;
	cairo_rounded_rect(cr, play_cx - disc * 0.5, cy - disc * 0.5, disc, disc, 10.0 * s);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.97);
	cairo_fill(cr);
	cairo_set_source_rgba(cr, 0.09, 0.09, 0.10, 0.97);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	if (app->media_playing) {
		double bw = 3.0 * s, bh = 11.0 * s, bg = 3.0 * s;
		cairo_rounded_rect(cr, play_cx - bg * 0.5 - bw, cy - bh * 0.5, bw, bh, 1.0 * s);
		cairo_fill(cr);
		cairo_rounded_rect(cr, play_cx + bg * 0.5, cy - bh * 0.5, bw, bh, 1.0 * s);
		cairo_fill(cr);
	} else {
		cairo_new_path(cr);
		cairo_move_to(cr, play_cx - 4.0 * s, cy - 6.0 * s);
		cairo_line_to(cr, play_cx - 4.0 * s, cy + 6.0 * s);
		cairo_line_to(cr, play_cx + 6.5 * s, cy);
		cairo_close_path(cr);
		cairo_set_line_width(cr, 2.0 * s);
		cairo_fill_preserve(cr);
		cairo_stroke(cr);
	}
	/* Prev / next: bar + triangle, no disc (quiet gray icons). */
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.86);
	cairo_set_line_width(cr, 1.4 * s);
	cairo_rounded_rect(cr, prev_cx - 7.0 * s, cy - 5.6 * s, 2.4 * s, 11.2 * s, 1.2 * s);
	cairo_fill(cr);
	cairo_new_path(cr);
	cairo_move_to(cr, prev_cx + 7.2 * s, cy - 6.0 * s);
	cairo_line_to(cr, prev_cx + 7.2 * s, cy + 6.0 * s);
	cairo_line_to(cr, prev_cx - 3.2 * s, cy);
	cairo_close_path(cr);
	cairo_fill_preserve(cr);
	cairo_stroke(cr);
	cairo_rounded_rect(cr, next_cx + 4.6 * s, cy - 5.6 * s, 2.4 * s, 11.2 * s, 1.2 * s);
	cairo_fill(cr);
	cairo_new_path(cr);
	cairo_move_to(cr, next_cx - 7.2 * s, cy - 6.0 * s);
	cairo_line_to(cr, next_cx - 7.2 * s, cy + 6.0 * s);
	cairo_line_to(cr, next_cx + 3.2 * s, cy);
	cairo_close_path(cr);
	cairo_fill_preserve(cr);
	cairo_stroke(cr);

	/* Elapsed / remaining line along the bottom edge: 18px insets, bottom 4,
	 * 2px high, track white .14, fill white .92. Only when length is known. */
	if (app->media_len_sec > 1.0) {
		double p = clamp_d(app->media_pos_sec / app->media_len_sec, 0.0, 1.0);
		double lx = 18.0, lw = W - 36.0, ly = H - 4.0 - 2.0;
		if (lw > 8.0) {
			cairo_rounded_rect(cr, lx, ly, lw, 2.0, 1.0);
			cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, DI_PILL_TRACK_A);
			cairo_fill(cr);
			double fw = lw * p;
			if (fw > 0.6) {
				cairo_rounded_rect(cr, lx, ly, fw, 2.0, 1.0);
				cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.92);
				cairo_fill(cr);
			}
		}
	}
}

/* Alert: the whole capsule pulses in grayscale (rounded to the CSS radius)
 * and a centred badge shows the bell + "时间到!" / "TIME'S UP!". No red. */
static void di_pill_draw_alert(cairo_t *cr, struct bar_app *app, int w, int h, double tsec) {
	(void)app;
	double W = (double)w, H = (double)h, cy = H * 0.5;
	double pulse = 0.5 + 0.5 * sin(tsec * 4.5);
	double rad = 20.0;
	if (rad > H * 0.5) rad = H * 0.5;
	/* Overlay confined to the capsule footprint (the CSS paints the base). */
	cairo_rounded_rect(cr, 1.0, 1.0, W - 2.0, H - 2.0, fmax(0.0, rad - 1.0));
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.035 + 0.06 * pulse);
	cairo_fill(cr);
	cairo_rounded_rect(cr, 1.4, 1.4, W - 2.8, H - 2.8, fmax(0.0, rad - 1.4));
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.20 + 0.42 * pulse);
	cairo_set_line_width(cr, 1.6);
	cairo_stroke(cr);

	const char *msg = TR("时间到!", "TIME'S UP!");
	const char *font = (h < 44) ? DI_PILL_ALERT_FONT_SM : DI_PILL_ALERT_FONT;
	double tw = di_pill_text_width(font, msg);
	double icon_w = 15.0, gap = 8.0;
	double badge_w = 12.0 + icon_w + gap + tw + 12.0;
	if (badge_w > W - 12.0) badge_w = W - 12.0;
	double badge_h = (h < 44) ? 24.0 : 30.0;
	double bx = (W - badge_w) * 0.5, by = cy - badge_h * 0.5;
	cairo_rounded_rect(cr, bx, by, badge_w, badge_h, 10.0);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.07 + 0.07 * pulse);
	cairo_fill(cr);
	cairo_rounded_rect(cr, bx + 0.6, by + 0.6, badge_w - 1.2, badge_h - 1.2, 9.4);
	cairo_set_source_rgba(cr, DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.34 + 0.46 * pulse);
	cairo_set_line_width(cr, 1.2);
	cairo_stroke(cr);
	di_pill_draw_bell_icon(cr, bx + 12.0 + icon_w * 0.5, cy, 0.88 + 0.12 * pulse);
	di_pill_draw_text(cr, msg, bx + 12.0 + icon_w + gap, cy, 0.0, font,
		DI_PILL_INK, DI_PILL_INK, DI_PILL_INK, 0.97, 0);
}

static void di_pill_draw_full_content(cairo_t *cr, struct bar_app *app, int w, int h) {
	time_t now = time(NULL);
	struct tm tm_n;
	localtime_r(&now, &tm_n);
	char tstr[16];
	snprintf(tstr, sizeof(tstr), "%02d:%02d", tm_n.tm_hour, tm_n.tm_min);
	double tsec = (double)g_get_monotonic_time() / 1e6;

	/* 1. Alert takes over the whole capsule in grayscale. */
	if (app->di_timer_alert) {
		di_pill_draw_alert(cr, app, w, h, tsec);
		return;
	}
	/* 2. Timer / focus: capsule replaces the clock slot. */
	if (app->di_timer_running || app->di_focus_running) {
		di_pill_draw_timer(cr, app, w, h, tstr, tsec);
		return;
	}
	/* 3. Compact player with transport controls. */
	if (di_pill_compact_mode(app)) {
		di_pill_draw_compact(cr, app, w, h, tsec);
		return;
	}
	/* 4. 48-bar mirrored ribbon behind the regular media / idle content. */
	if (app->media_playing) di_pill_draw_spectrum(cr, app, w, h, tsec);
	/* 5. Regular media row or idle clock. */
	di_pill_draw_regular(cr, app, w, h, &tm_n, tstr, tsec);
}

/* Custom OLED Collapsed Dynamic Island Pill Renderer (grayscale redesign). */
static void on_notch_pill_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app || w < 20 || h < 12) return;
	sync_bar_input_region(app);

	double min_t = clamp_d(app->pill_min_clock_a, 0.0, 1.0);
	if (app->island_minimal_mode && min_t >= 0.995) {
		time_t now = time(NULL);
		struct tm tm_n;
		localtime_r(&now, &tm_n);
		char tstr[16];
		snprintf(tstr, sizeof(tstr), "%02d:%02d", tm_n.tm_hour, tm_n.tm_min);
		double cell = 1.6, pgap = 0.6;
		double px_h = 7.0 * (cell + pgap) - pgap;
		di_draw_px_text(cr, (double)w * 0.5, ((double)h - px_h) * 0.5, tstr,
			cell, pgap, 1, false, 0.96, 0.96, 0.98, 0.98, 1);
		return;
	}
	if (!app->island_minimal_mode && min_t <= 0.005) {
		di_pill_draw_full_content(cr, app, w, h);
		return;
	}

	/* Smooth crossfade between full pill content and centered mini pixel clock:
	 * full content fades out gently as the capsule narrows, while the mini clock
	 * starts emerging early so the pill never collapses empty before popping in. */
	double ft = clamp_d(min_t / 0.72, 0.0, 1.0);
	double full_a = 1.0 - ft * ft * (3.0 - 2.0 * ft);
	double ct = clamp_d((min_t - 0.16) / 0.66, 0.0, 1.0);
	double clock_a = ct * ct * (3.0 - 2.0 * ct);

	if (full_a > 0.01) {
		cairo_push_group(cr);
		di_pill_draw_full_content(cr, app, w, h);
		cairo_pop_group_to_source(cr);
		cairo_paint_with_alpha(cr, full_a);
	}
	if (clock_a > 0.01) {
		time_t now = time(NULL);
		struct tm tm_n;
		localtime_r(&now, &tm_n);
		char tstr[16];
		snprintf(tstr, sizeof(tstr), "%02d:%02d", tm_n.tm_hour, tm_n.tm_min);
		double cell = 1.6, pgap = 0.6;
		double px_h = 7.0 * (cell + pgap) - pgap;
		double dy = (1.0 - clock_a) * 2.0;
		di_draw_px_text(cr, (double)w * 0.5, ((double)h - px_h) * 0.5 + dy, tstr,
			cell, pgap, 1, false, 0.96, 0.96, 0.98, 0.98 * clock_a, 1);
	}
}

/* Floating 54px preview capsule page rendered inside island_win overlay (v86). */
static void on_pill_preview_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app || w < 20 || h < 12) return;
	di_pill_draw_full_content(cr, app, w, h);
}

static void on_pill_preview_clicked(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data) {
	(void)gesture; (void)n_press; (void)y;
	struct bar_app *app = data;
	if (!app || !app->pill_preview_area) return;
	island_cancel_leave_timer(app);
	if (app->di_timer_alert) {
		app->di_timer_alert = false;
		hide_island(app);
		if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
		return;
	}
	if (di_pill_compact_mode(app)) {
		double cw = (double)gtk_widget_get_width(app->pill_preview_area);
		if (cw > 40.0 && x >= cw - 90.0) {
			if (x < cw - 60.0) {
				on_media_prev_clicked(NULL, app);
			} else if (x < cw - 30.0) {
				on_media_playpause_clicked(NULL, app);
			} else {
				on_media_next_clicked(NULL, app);
			}
			gtk_widget_queue_draw(app->pill_preview_area);
			return;
		}
	}
	/* Seamlessly expand in-place from the 54px floating preview into the full hub panel */
	show_island(app, ISLAND_SINGLE_HUB, GTK_WIDGET(app->notch_btn));
}

static GtkWidget *build_pill_preview_page(struct bar_app *app) {
	app->pill_preview_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->pill_preview_area, TRUE);
	gtk_widget_set_vexpand(app->pill_preview_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->pill_preview_area),
		on_pill_preview_draw, app, NULL);
	GtkGesture *clk = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(clk), GDK_BUTTON_PRIMARY);
	g_signal_connect(clk, "pressed", G_CALLBACK(on_pill_preview_clicked), app);
	gtk_widget_add_controller(app->pill_preview_area, GTK_EVENT_CONTROLLER(clk));
	return app->pill_preview_area;
}

static void ref_chip_set_active(GtkWidget *w, bool on) {
	if (!w) return;
	if (on) gtk_widget_add_css_class(w, "ref-chip-active");
	else gtk_widget_remove_css_class(w, "ref-chip-active");
}

/* Single source of truth for which hub view is showing (0 clock, 1 media,
 * 2 time tools) and for the floating chips' visibility / active state. */
static void hub_apply_view(struct bar_app *app, int idx) {
	if (!app) return;
	bool media_on = app->media_available && app->media_track_str[0];
	if (idx < 0 || idx > 2) idx = 0;
	if (idx == 1 && !media_on) idx = 0;
	if (idx == 2 && app->hub_active_tab != 2) app->hub_prev_tab = app->hub_active_tab;
	if (idx != 1 && app->media_panel_mode != 0) app->media_panel_mode = 0;
	app->hub_active_tab = idx;

	static const char *names[3] = {"dash", "media", "time"};
	if (app->hub_stack) {
		gtk_stack_set_visible_child_name(GTK_STACK(app->hub_stack), names[idx]);
	}
	if (idx == 1) start_media_eq_capture(app);
	if (app->hub_stack && app->hub_anim_tick == 0) {
		app->eq_last_us = 0;
		app->hub_anim_tick = gtk_widget_add_tick_callback(
			app->hub_stack, on_media_eq_tick, app, NULL);
	}
	if (app->hub_dash_area) gtk_widget_queue_draw(app->hub_dash_area);
	if (app->hub_media_area) gtk_widget_queue_draw(app->hub_media_area);
	if (app->hub_time_area) gtk_widget_queue_draw(app->hub_time_area);

	hub_media_panel_sync(app);
	if (app->hub_media_ctrls) {
		gtk_widget_set_visible(app->hub_media_ctrls,
			idx == 1 && app->media_panel_mode == 0);
	}
	if (app->hub_chips) gtk_widget_set_visible(app->hub_chips, idx != 2);
	if (app->hub_back_chip) gtk_widget_set_visible(app->hub_back_chip, idx == 2);
	if (app->hub_lyrics_btn) {
		gtk_widget_set_visible(app->hub_lyrics_btn,
			idx != 2 && media_on && app->media_lyrics_enabled);
		ref_chip_set_active(app->hub_lyrics_btn, idx == 1 && app->show_lyrics);
	}
	if (app->hub_clock_chip) {
		gtk_widget_set_visible(app->hub_clock_chip, idx != 2 && media_on);
		gtk_button_set_label(GTK_BUTTON(app->hub_clock_chip),
			idx == 0 ? "󰝚" : "󰥔");
		ref_chip_set_active(app->hub_clock_chip, idx == 0);
	}
	if (app->hub_mixer_btn) {
		gtk_widget_set_visible(app->hub_mixer_btn, idx == 1);
		ref_chip_set_active(app->hub_mixer_btn, app->media_panel_mode == 1);
	}
	if (app->hub_queue_btn) {
		gtk_widget_set_visible(app->hub_queue_btn, idx == 1);
		ref_chip_set_active(app->hub_queue_btn, app->media_panel_mode == 2);
	}
	if (app->hub_time_chip) {
		gtk_widget_set_visible(app->hub_time_chip, idx != 2);
		ref_chip_set_active(app->hub_time_chip, idx == 2);
	}
	if (app->hub_pin_chip) {
		ref_chip_set_active(app->hub_pin_chip, app->island_pinned);
	}
}

static void on_hub_tab_clicked(GtkButton *btn, gpointer data) {
	struct bar_app *app = data;
	int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "hub-tab"));
	if (app->island_page != ISLAND_SINGLE_HUB) {
		show_island(app, ISLAND_SINGLE_HUB, GTK_WIDGET(btn));
	}
	hub_apply_view(app, idx);
}

/* Tab 0: OLED Pixel-Art Rolling Clock + Compact Telemetry + 3-Column 20-Segment BarMeters */
static void on_hub_dash_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	double margin = 20.0, top = 52.0, bottom = 18.0;
	double meter_w = 164.0, gap = 18.0;
	double left_x = margin;
	double left_w = fmax(240.0, (double)w - margin * 2.0 - meter_w - gap);
	double cxm = left_x + left_w * 0.5;

	/* Ensure clock digits initialized */
	time_t now = time(NULL);
	struct tm tm_n;
	localtime_r(&now, &tm_n);
	if (app->di_clk_curr[0] == '\0') {
		snprintf(app->di_clk_curr, sizeof(app->di_clk_curr), "%02d%02d%02d",
			tm_n.tm_hour % 100, tm_n.tm_min % 100, tm_n.tm_sec % 100);
		memcpy(app->di_clk_prev, app->di_clk_curr, 7);
		for (int i = 0; i < 6; i++) app->di_clk_roll[i] = 1.0;
	}

	/* Giant 5x7 Pixel Clock: HH:MM + smaller SS on right, date strip below.
	 * Geometry mirrors PixelClock.qml: cell 8, gap 2, seconds 4/1.4. */
	double cell = 8.2, pgap = 2.2;
	double step = cell + pgap;
	double scell = 4.2, sgap = 1.4;
	double sstep = scell + sgap;

	double hh_w = (5 + 1 + 5) * step - pgap;
	double col_w = 2 * step - pgap;
	double mm_w = (5 + 1 + 5) * step - pgap;
	double ss_w = (5 + 1 + 5) * sstep - sgap;
	double total_clk_w = hh_w + step + col_w + step + mm_w + 12.0 + ss_w;
	double clk_x = cxm - total_clk_w * 0.5;
	double clk_y = top + 52.0;

	/* H0, H1 */
	di_draw_px_glyph_roll(cr, clk_x, clk_y, app->di_clk_prev[0], app->di_clk_curr[0],
		app->di_clk_roll[0], cell, pgap, true, 0.96, 0.96, 0.96, 0.98);
	di_draw_px_glyph_roll(cr, clk_x + 6.0 * step, clk_y, app->di_clk_prev[1], app->di_clk_curr[1],
		app->di_clk_roll[1], cell, pgap, true, 0.96, 0.96, 0.96, 0.98);

	/* Pulsing Colon */
	double colon_x = clk_x + hh_w + step;
	double colon_a = 0.55 + 0.45 * (0.5 + 0.5 * sin(app->di_shimmer_phase * 1.4));
	di_draw_px_glyph_roll(cr, colon_x, clk_y, ':', ':', 1.0, cell, pgap, true,
		0.92, 0.92, 0.92, colon_a);

	/* M0, M1 */
	double mm_x = colon_x + col_w + step;
	di_draw_px_glyph_roll(cr, mm_x, clk_y, app->di_clk_prev[2], app->di_clk_curr[2],
		app->di_clk_roll[2], cell, pgap, true, 0.96, 0.96, 0.96, 0.98);
	di_draw_px_glyph_roll(cr, mm_x + 6.0 * step, clk_y, app->di_clk_prev[3], app->di_clk_curr[3],
		app->di_clk_roll[3], cell, pgap, true, 0.96, 0.96, 0.96, 0.98);

	/* Smaller Seconds S0, S1 aligned to bottom of HH:MM */
	double ss_x = mm_x + mm_w + 12.0;
	double main_h = 7.0 * step - pgap;
	double sec_h = 7.0 * sstep - sgap;
	double ss_y = clk_y + main_h - sec_h;
	di_draw_px_glyph_roll(cr, ss_x, ss_y, app->di_clk_prev[4], app->di_clk_curr[4],
		app->di_clk_roll[4], scell, sgap, true, 0.55, 0.55, 0.55, 0.95);
	di_draw_px_glyph_roll(cr, ss_x + 6.0 * sstep, ss_y, app->di_clk_prev[5], app->di_clk_curr[5],
		app->di_clk_roll[5], scell, sgap, true, 0.55, 0.55, 0.55, 0.95);

	/* Pixel-Art Date Strip underneath: "PERŞEMBE · 06 AĞUSTOS" like the
	 * reference (English when the locale is neither Turkish nor Chinese). */
	static const char *const days_en[7] = {"SUNDAY","MONDAY","TUESDAY","WEDNESDAY","THURSDAY","FRIDAY","SATURDAY"};
	static const char *const mons_en[12] = {
		"JANUARY","FEBRUARY","MARCH","APRIL","MAY","JUNE",
		"JULY","AUGUST","SEPTEMBER","OCTOBER","NOVEMBER","DECEMBER"
	};
	static const char *const days_tr[7] = {
		"PAZAR","PAZARTESİ","SALI","ÇARŞAMBA","PERŞEMBE","CUMA","CUMARTESİ"
	};
	static const char *const mons_tr[12] = {
		"OCAK","ŞUBAT","MART","NİSAN","MAYIS","HAZİRAN",
		"TEMMUZ","AĞUSTOS","EYLÜL","EKİM","KASIM","ARALIK"
	};
	const char *loc = getenv("LC_ALL");
	if (!loc || !loc[0]) loc = getenv("LANG");
	bool tr_locale = loc && g_ascii_strncasecmp(loc, "tr", 2) == 0;
	char date_px[64];
	snprintf(date_px, sizeof(date_px), "%s · %02d %s",
		tr_locale ? days_tr[tm_n.tm_wday % 7] : days_en[tm_n.tm_wday % 7],
		tm_n.tm_mday,
		tr_locale ? mons_tr[tm_n.tm_mon % 12] : mons_en[tm_n.tm_mon % 12]);
	di_draw_px_text(cr, cxm, clk_y + main_h + 30.0, date_px,
		2.8, 1.0, 1, false, 0.56, 0.56, 0.56, 0.94, 1);

	/* Right: 3-Column 20-Segment Interactive Vertical BarMeters */
	di_draw_barmeters(cr, app, (double)w - margin - meter_w, top, meter_w,
		(double)h - top - bottom);
}

/* Tab 1: OLED Media Player (Rounded Art + Mirrored CAVA Spectrum + Progress + BarMeters) */
#define LYRIC_LAYOUT_CACHE_N 8
struct lyric_layout_entry {
	char *txt;
	char *font;
	double max_w;
	PangoLayout *pl;
	guint64 stamp;
};
static struct lyric_layout_entry lyric_layout_cache[LYRIC_LAYOUT_CACHE_N];
static guint64 lyric_layout_tick;

static void di_draw_lyrics_line(cairo_t *cr, const char *txt, double cx, double cy,
		double max_w, const char *font, double r, double g, double b, double a) {
	if (!txt || !txt[0]) return;
	PangoLayout *pl = NULL;
	int slot = -1, oldest = 0;
	guint64 oldest_stamp = G_MAXUINT64;
	for (int i = 0; i < LYRIC_LAYOUT_CACHE_N; i++) {
		struct lyric_layout_entry *e = &lyric_layout_cache[i];
		if (!e->pl) { oldest = i; oldest_stamp = 0; break; }
		if (fabs(e->max_w - max_w) < 0.01 && strcmp(e->txt, txt) == 0 &&
				strcmp(e->font, font) == 0) {
			slot = i;
			break;
		}
		if (e->stamp < oldest_stamp) { oldest_stamp = e->stamp; oldest = i; }
	}
	if (slot >= 0) {
		struct lyric_layout_entry *e = &lyric_layout_cache[slot];
		pl = e->pl;
		pango_cairo_update_layout(cr, pl);
		e->stamp = ++lyric_layout_tick;
	} else {
		struct lyric_layout_entry *e = &lyric_layout_cache[oldest];
		if (e->pl) {
			g_object_unref(e->pl);
			g_free(e->txt);
			g_free(e->font);
			memset(e, 0, sizeof(*e));
		}
		pl = pango_cairo_create_layout(cr);
		PangoFontDescription *fd = pango_font_description_from_string(font);
		pango_layout_set_font_description(pl, fd);
		pango_font_description_free(fd);
		pango_layout_set_text(pl, txt, -1);
		pango_layout_set_width(pl, (int)(max_w * PANGO_SCALE));
		pango_layout_set_alignment(pl, PANGO_ALIGN_CENTER);
		pango_layout_set_ellipsize(pl, PANGO_ELLIPSIZE_END);
		pango_layout_set_single_paragraph_mode(pl, TRUE);
		e->txt = g_strdup(txt);
		e->font = g_strdup(font);
		e->max_w = max_w;
		e->pl = pl;
		e->stamp = ++lyric_layout_tick;
	}
	int ph = 0;
	pango_layout_get_pixel_size(pl, NULL, &ph);
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_move_to(cr, cx - max_w * 0.5, cy - ph * 0.5);
	pango_cairo_show_layout(cr, pl);
}

static void di_draw_lyrics(cairo_t *cr, struct bar_app *app, double x, double w,
		double cy, double area_h) {
	(void)area_h;
	double cx = x + w * 0.5;
	double max_w = fmax(80.0, w - 16.0);
	if (app->lyric_loading) {
		di_draw_lyrics_line(cr, TR("正在搜索歌词…", "Searching lyrics…"), cx, cy,
			max_w, "Bricolage Grotesque Italic 8.5", 0.55, 0.55, 0.55, 0.92);
		return;
	}
	if (!app->lyric_available || app->lyric_count <= 0) {
		di_draw_lyrics_line(cr, TR("未找到歌词", "No lyrics found"), cx, cy,
			max_w, "Bricolage Grotesque Italic 8.5", 0.55, 0.55, 0.55, 0.92);
		return;
	}
	if (!app->lyric_synced) {
		di_draw_lyrics_line(cr, TR("歌词没有时间轴", "Lyrics are not synced"), cx, cy,
			max_w, "Bricolage Grotesque Italic 8.5", 0.55, 0.55, 0.55, 0.92);
		return;
	}
	int idx = -1;
	double pos = app->media_pos_sec + 0.25;
	for (int i = 0; i < app->lyric_count; i++) {
		if (app->lyric_lines[i].t <= pos) idx = i;
		else break;
	}
	if (idx < 0) idx = 0;
	const char *prev = (idx > 0) ? app->lyric_lines[idx - 1].text : "";
	const char *cur = (idx < app->lyric_count) ? app->lyric_lines[idx].text : "";
	const char *next = (idx + 1 < app->lyric_count) ? app->lyric_lines[idx + 1].text : "";
	di_draw_lyrics_line(cr, prev, cx, cy - 21.0, max_w, "Bricolage Grotesque 7",
		0.58, 0.58, 0.58, 0.72);
	di_draw_lyrics_line(cr, cur, cx, cy, max_w, "Bricolage Grotesque Bold 10",
		0.97, 0.97, 0.97, 0.98);
	di_draw_lyrics_line(cr, next, cx, cy + 21.0, max_w, "Bricolage Grotesque 7",
		0.58, 0.58, 0.58, 0.72);
}

static void on_device_card_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h,
		gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app) return;
	/* The outer island card already paints the dark rounded surface + border;
	 * keep this page transparent so it never reads as a second stacked card. */

	bool on = app->device_event_on;
	bool mic = (app->device_event_type == 1);
	double cy = (double)h * 0.5;
	double bx = 24.0, bs = 44.0, by = cy - bs * 0.5;

	/* Concentric outline around the icon plate (reference device card). */
	cairo_rounded_rect(cr, bx - 5.0, by - 5.0, bs + 10.0, bs + 10.0, 18.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, on ? 0.10 : 0.06);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	/* Grayscale plate: light plate + dark ink when the device is in use,
	 * dark plate + muted light ink when it is off. No green / accent colour. */
	cairo_rounded_rect(cr, bx, by, bs, bs, 14.0);
	if (on) cairo_set_source_rgba(cr, 0.955, 0.955, 0.965, 0.98);
	else cairo_set_source_rgba(cr, 0.16, 0.16, 0.16, 0.96);
	cairo_fill(cr);
	if (!on) {
		cairo_rounded_rect(cr, bx + 0.5, by + 0.5, bs - 1.0, bs - 1.0, 14.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
	}

	cairo_save(cr);
	cairo_set_line_width(cr, 2.1);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	if (on) cairo_set_source_rgba(cr, 0.085, 0.085, 0.085, 0.96);
	else cairo_set_source_rgba(cr, 0.72, 0.72, 0.72, 0.92);
	double icx = bx + bs * 0.5;
	if (mic) {
		cairo_rounded_rect(cr, icx - 5.0, by + 9.5, 10.0, 15.5, 5.0);
		cairo_stroke(cr);
		cairo_arc(cr, icx, by + 21.5, 9.0, 0.0, M_PI);
		cairo_stroke(cr);
		cairo_move_to(cr, icx, by + 30.5);
		cairo_line_to(cr, icx, by + 35.5);
		cairo_stroke(cr);
		cairo_move_to(cr, icx - 5.0, by + 35.5);
		cairo_line_to(cr, icx + 5.0, by + 35.5);
		cairo_stroke(cr);
	} else {
		cairo_rounded_rect(cr, bx + 10.0, by + 16.0, bs - 20.0, 14.0, 4.0);
		cairo_stroke(cr);
		cairo_arc(cr, icx, by + 23.0, 4.8, 0.0, 2.0 * M_PI);
		cairo_stroke(cr);
		cairo_move_to(cr, bx + 16.0, by + 16.0);
		cairo_line_to(cr, bx + 19.5, by + 11.0);
		cairo_line_to(cr, bx + 24.5, by + 11.0);
		cairo_line_to(cr, bx + 28.0, by + 16.0);
		cairo_stroke(cr);
	}
	cairo_restore(cr);

	const char *title;
	char sub[128];
	if (mic) {
		title = on ? TR("麦克风已开启", "Microphone active")
			: TR("麦克风已关闭", "Microphone off");
		snprintf(sub, sizeof(sub), "%s",
			on ? TR("有应用正在使用麦克风", "An app is using the microphone")
			   : TR("音频输入已停止", "Audio input stopped"));
	} else {
		title = on ? TR("摄像头已开启", "Camera in use")
			: TR("摄像头已关闭", "Camera turned off");
		snprintf(sub, sizeof(sub), "%s",
			on ? TR("有应用正在使用摄像头", "An app is capturing video")
			   : TR("视频流已停止", "Video stream ended"));
	}
	double tx = bx + bs + 18.0;
	v2_draw_text(cr, title, tx, cy - 11.0, "Bricolage Grotesque Bold 11.25",
		on ? 0.98 : 0.88, on ? 0.98 : 0.88, on ? 0.98 : 0.92, 0.98, 0);
	v2_draw_text_ellip(cr, sub, tx, cy + 13.0, (double)w - tx - 22.0,
		"Bricolage Grotesque 8.25", 0.60, 0.60, 0.60, 0.94, 0);
}

static void di_draw_mixer_panel(cairo_t *cr, struct bar_app *app, int w, int h) {
	guint n = app->app_streams ? app->app_streams->len : 0;
	char hdr[96];
	if (n > 0) snprintf(hdr, sizeof(hdr), TR("每应用音量  ·  %u 个音频流", "APP VOLUME  ·  %u STREAMS"), n);
	else snprintf(hdr, sizeof(hdr), "%s", TR("每应用音量", "APP VOLUME"));
	v2_draw_text(cr, hdr, 24.0, 28.0,
		"Bricolage Grotesque Bold 11.5", 0.90, 0.90, 0.93, 0.96, 0);

	if (n == 0) {
		cairo_rounded_rect(cr, 20.0, 56.0, (double)w - 40.0, (double)h - 76.0, 16.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.035);
		cairo_fill(cr);
		v2_draw_text(cr, "󰖁", (double)w * 0.5, (double)h * 0.44,
			"JetBrainsMono Nerd Font 26", 0.46, 0.46, 0.50, 0.90, 1);
		v2_draw_text(cr, TR("暂无正在播放音频的应用", "No apps are playing audio"),
			(double)w * 0.5, (double)h * 0.58, "Bricolage Grotesque 11.5", 0.56, 0.56, 0.60, 0.92, 1);
		return;
	}

	double row_y = 54.0, row_h = 44.0;
	int max_rows = (int)(((double)h - row_y - 12.0) / row_h);
	if (max_rows < 1) max_rows = 1;
	for (guint i = 0; i < n && (int)i < max_rows; i++) {
		struct app_stream *s = g_ptr_array_index(app->app_streams, i);
		double ry = row_y + (double)i * row_h;
		double cy = ry + row_h * 0.5;
		bool dragging = ((int)i == app->mixer_drag_row);

		/* Sleek per-app row card */
		cairo_rounded_rect(cr, 20.0, ry + 3.0, (double)w - 40.0, row_h - 6.0, 12.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, dragging ? 0.095 : 0.045);
		cairo_fill(cr);

		/* Active indicator dot + app name */
		cairo_arc(cr, 34.0, cy, 3.0, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, (s->active && !s->muted) ? 0.92 : 0.24);
		cairo_fill(cr);
		v2_draw_text_ellip(cr, s->name, 46.0, cy, 152.0, "Bricolage Grotesque Bold 11.5",
			s->muted ? 0.52 : 0.94, s->muted ? 0.52 : 0.94, s->muted ? 0.56 : 0.97, 0.96, 0);

		/* Smooth pill volume slider with glowing handle */
		double bx = 212.0, bw = fmax(60.0, (double)w - bx - 112.0);
		double fill = clamp_d((double)s->volume / 100.0, 0.0, 1.0);
		cairo_rounded_rect(cr, bx, cy - 3.5, bw, 7.0, 3.5);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.12);
		cairo_fill(cr);
		if (fill > 0.005) {
			cairo_rounded_rect(cr, bx, cy - 3.5, bw * fill, 7.0, 3.5);
			cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, s->muted ? 0.30 : 0.94);
			cairo_fill(cr);
		}
		double kx = bx + bw * fill;
		cairo_arc(cr, kx, cy, dragging ? 6.5 : 5.2, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, s->muted ? 0.45 : 0.98);
		cairo_fill(cr);

		/* Percentage readout */
		char vbuf[16];
		snprintf(vbuf, sizeof(vbuf), "%d%%", s->volume);
		v2_draw_text(cr, vbuf, (double)w - 66.0, cy,
			"JetBrainsMono Nerd Font Bold 10.5", 0.72, 0.72, 0.76, 0.94, 2);

		/* Circular mute toggle button */
		double mx = (double)w - 38.0;
		cairo_arc(cr, mx, cy, 13.0, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, s->muted ? 0.16 : 0.07);
		cairo_fill(cr);
		v2_draw_text(cr, s->muted ? "󰖁" : "󰕾", mx, cy,
			"JetBrainsMono Nerd Font 12.5",
			s->muted ? 0.56 : 0.94, s->muted ? 0.56 : 0.94, s->muted ? 0.60 : 0.97, 0.96, 1);
	}
	if (n > (guint)max_rows) {
		char more[96];
		snprintf(more, sizeof(more), TR("还有 %u 个应用…", "+%u more apps…"), n - (guint)max_rows);
		v2_draw_text(cr, more, (double)w - 24.0, (double)h - 10.0,
			"Bricolage Grotesque 10", 0.50, 0.50, 0.56, 0.88, 2);
	}
}

static void di_draw_queue_panel(cairo_t *cr, struct bar_app *app, int w, int h) {
	guint n = app->queue_tracks ? app->queue_tracks->len : 0;
	char hdr[96];
	if (n > 0) snprintf(hdr, sizeof(hdr), TR("播放列表  ·  %u 首", "PLAYLIST  ·  %u TRACKS"), n);
	else snprintf(hdr, sizeof(hdr), "%s", TR("播放列表", "PLAYLIST"));
	v2_draw_text(cr, hdr, 24.0, 28.0,
		"Bricolage Grotesque Bold 11.5", 0.90, 0.90, 0.93, 0.96, 0);

	if (app->queue_busy && !app->queue_loaded) {
		v2_draw_text(cr, TR("正在读取播放列表…", "Loading playlist…"),
			(double)w * 0.5, (double)h * 0.52, "Bricolage Grotesque 11.5", 0.58, 0.58, 0.64, 0.92, 1);
		return;
	}
	if (!app->queue_supported || n == 0) {
		cairo_rounded_rect(cr, 20.0, 56.0, (double)w - 40.0, (double)h - 76.0, 16.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.035);
		cairo_fill(cr);
		v2_draw_text(cr, "󰐑", (double)w * 0.5, (double)h * 0.42,
			"JetBrainsMono Nerd Font 26", 0.46, 0.46, 0.50, 0.90, 1);
		const char *msg = !app->queue_supported
			? TR("当前播放器未暴露 MPRIS 播放列表接口", "Player does not expose MPRIS TrackList")
			: TR("播放列表为空", "Playlist is empty");
		v2_draw_text(cr, msg, (double)w * 0.5, (double)h * 0.56,
			"Bricolage Grotesque 11.5", 0.62, 0.62, 0.66, 0.94, 1);
		if (app->media_track_str[0]) {
			char cur[180];
			snprintf(cur, sizeof(cur), TR("正在播放：%s", "Now playing: %s"), app->media_track_str);
			v2_draw_text_ellip(cr, cur, (double)w * 0.5, (double)h * 0.68, (double)w - 96.0,
				"Bricolage Grotesque 10.5", 0.48, 0.48, 0.54, 0.88, 1);
		}
		return;
	}

	double row_y = 54.0, row_h = 42.0;
	int max_rows = (int)(((double)h - row_y - 14.0) / row_h);
	if (max_rows < 1) max_rows = 1;
	for (guint i = 0; i < n && (int)i < max_rows; i++) {
		struct queue_track *t = g_ptr_array_index(app->queue_tracks, i);
		double ry = row_y + (double)i * row_h;
		bool is_cur = (app->media_track_str[0] && t->title[0] &&
			strcmp(app->media_track_str, t->title) == 0);

		cairo_rounded_rect(cr, 20.0, ry + 3.0, (double)w - 40.0, row_h - 6.0, 12.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, is_cur ? 0.11 : 0.042);
		cairo_fill(cr);

		char num[16];
		snprintf(num, sizeof(num), "%02u", i + 1);
		v2_draw_text(cr, is_cur ? "󰐊" : num, 40.0, ry + row_h * 0.5,
			"JetBrainsMono Nerd Font Bold 10.5",
			is_cur ? 0.98 : 0.52, is_cur ? 0.98 : 0.52, is_cur ? 1.0 : 0.58, 0.94, 1);
		v2_draw_text_ellip(cr, t->title[0] ? t->title : "—", 60.0,
			t->artist[0] ? (ry + 15.0) : (ry + row_h * 0.5),
			(double)w - 96.0, "Bricolage Grotesque Bold 11.5",
			0.95, 0.95, 0.98, 0.96, 0);
		if (t->artist[0]) {
			v2_draw_text_ellip(cr, t->artist, 60.0, ry + 30.0,
				(double)w - 96.0, "Bricolage Grotesque 10", 0.56, 0.56, 0.62, 0.90, 0);
		}
	}
	if (n > (guint)max_rows) {
		char more[64];
		snprintf(more, sizeof(more), TR("还有 %u 首…", "+%u more…"), n - (guint)max_rows);
		v2_draw_text(cr, more, (double)w - 24.0, (double)h - 10.0,
			"Bricolage Grotesque 10", 0.50, 0.50, 0.56, 0.88, 2);
	}
}

static void on_call_card_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h,
		gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app) return;
	/* The outer island card already paints the dark rounded surface + border;
	 * this page stays transparent so the ring / buttons float on that card. */

	const char *appname = app->call_app[0] ? app->call_app : TR("通话", "Call");
	const char *title = app->call_title[0] ? app->call_title : TR("语音通话", "Voice call");
	bool big = app->call_ringing && !app->call_answering;
	if (big) {
		double cx = (double)w * 0.5;
		double icy = 64.0;
		/* Grayscale radar rings: alpha pulse only, no accent colour. */
		for (int i = 0; i < 3; i++) {
			double p = fmod(app->call_phase * 0.55 + (double)i / 3.0, 1.0);
			double r = 31.0 + p * 24.0;
			cairo_arc(cr, cx, icy, r, 0.0, 2.0 * M_PI);
			cairo_set_source_rgba(cr, 0.92, 0.92, 0.92, (1.0 - p) * 0.34);
			cairo_set_line_width(cr, 1.4);
			cairo_stroke(cr);
		}
		/* 62px dark circular plate with a white handset + incoming arrow. */
		cairo_arc(cr, cx, icy, 31.0, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 0.13, 0.13, 0.13, 0.97);
		cairo_fill_preserve(cr);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.15);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
		ref_svg_draw(cr, ref_svg_phone(true), cx - 13.0, icy - 13.0, 26.0, 26.0,
			0.98, 0.98, 0.98, 0.98);

		di_draw_lyrics_line(cr, title, cx, 118.0, (double)w - 40.0,
			"Bricolage Grotesque Bold 12.75", 0.97, 0.97, 0.97, 0.98);
		char sub[256];
		snprintf(sub, sizeof(sub), "%s · %s", appname,
			TR("来电", "Incoming call"));
		di_draw_lyrics_line(cr, sub, cx, 142.0, (double)w - 44.0,
			"Bricolage Grotesque 8.25", 0.60, 0.60, 0.60, 0.94);

		/* Action buttons stay at the hit-test geometry used by
		 * on_call_card_pressed(): x = w/2 +- 52, y = h - 64, r = 24. */
		double by = (double)h - 64.0;
		double ax = (double)w * 0.5 - 52.0;
		double dx = (double)w * 0.5 + 52.0;
		bool can_acc = app->call_accept_id[0] != '\0';
		bool can_dec = app->call_decline_id[0] != '\0';
		/* Reference semantic exception: green accept / red decline. */
		cairo_arc(cr, ax, by, 24.0, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 0.155, 0.43, 0.26, can_acc ? 0.96 : 0.32);
		cairo_fill(cr);
		ref_svg_draw(cr, ref_svg_phone(false), ax - 9.0, by - 9.0, 18.0, 18.0,
			1.0, 1.0, 1.0, can_acc ? 0.98 : 0.50);
		cairo_arc(cr, dx, by, 24.0, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 0.48, 0.20, 0.21, can_dec ? 0.96 : 0.32);
		cairo_fill(cr);
		ref_svg_draw(cr, ref_svg_hangup(), dx - 10.0, by - 10.0, 20.0, 20.0,
			1.0, 1.0, 1.0, can_dec ? 0.98 : 0.50);
		v2_draw_text(cr, TR("接听", "Accept"), ax, by + 36.0,
			"Bricolage Grotesque 7.9", 0.76, 0.76, 0.76, 0.94, 1);
		v2_draw_text(cr, TR("拒绝", "Decline"), dx, by + 36.0,
			"Bricolage Grotesque 7.9", 0.76, 0.76, 0.76, 0.94, 1);
	} else {
		double cy = (double)h * 0.5;
		double icx = 44.0;
		double tx = 82.0;
		double tw = (double)w - tx - 62.0;
		cairo_arc(cr, icx, cy, 25.0, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 0.13, 0.13, 0.13, 0.97);
		cairo_fill_preserve(cr);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.15);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
		ref_svg_draw(cr, ref_svg_phone(false), icx - 11.0, cy - 11.0, 22.0, 22.0,
			0.98, 0.98, 0.98, 0.98);
		char appup[96];
		g_strlcpy(appup, appname, sizeof(appup));
		for (char *p = appup; *p; p++) *p = (char)g_ascii_toupper(*p);
		ref_draw_text_spaced(cr, appup, tx, 34.0, tw,
			"Bricolage Grotesque DemiBold 7.1", 1.1, 0.60, 0.60, 0.60, 0.94, 0);
		v2_draw_text_ellip(cr, title, tx, 58.0, tw,
			"Bricolage Grotesque Bold 12", 0.97, 0.97, 0.97, 0.98, 0);
		char dur[64];
		if (app->call_active && app->call_start_us > 0) {
			gint64 secs = (g_get_monotonic_time() - app->call_start_us) / G_USEC_PER_SEC;
			if (secs < 0) secs = 0;
			long hh = (long)(secs / 3600);
			long mm = (long)((secs % 3600) / 60);
			long ss = (long)(secs % 60);
			if (hh > 0) snprintf(dur, sizeof(dur), "%ld:%02ld:%02ld", hh, mm, ss);
			else snprintf(dur, sizeof(dur), "%02ld:%02ld", mm, ss);
		} else if (app->call_answering) {
			snprintf(dur, sizeof(dur), "%s", TR("正在连接…", "Connecting…"));
		} else {
			dur[0] = '\0';
		}
		if (dur[0]) {
			v2_draw_text(cr, dur, tx, 82.0, "Bricolage Grotesque 8.25",
				0.60, 0.60, 0.60, 0.94, 0);
		}
	}
	/* Manual close / hang-up chip; on_call_card_pressed() accepts
	 * x >= w-44 && y <= 40, which covers the whole 26px chip at (w-28, 26). */
	ref_draw_close_chip(cr, (double)w - 28.0, 26.0, 13.0, 0.06, 0.58);
}

/* Portrait 168x254 album-art card: cover-fill crop, bottom scrim and the
 * title/player caption over it, as in the reference media panel. */
static void di_draw_cover_card(cairo_t *cr, struct bar_app *app, double x, double y,
		double w, double h, double r) {
	cairo_save(cr);
	cairo_rounded_rect(cr, x, y, w, h, r);
	cairo_clip(cr);
	cairo_set_source_rgb(cr, 0.055, 0.055, 0.055);
	cairo_paint(cr);
	if (app->media_art_tex) {
		media_art_paint(cr, app, x, y, w, h, 1);
	} else {
		v2_draw_text(cr, "󰝚", x + w * 0.5, y + h * 0.38, "JetBrainsMono Nerd Font 46",
			0.26, 0.26, 0.26, 0.95, 1);
	}
	/* Flat bottom scrim so the caption stays legible over any art. */
	cairo_rectangle(cr, x, y + h * 0.60, w, h * 0.40);
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.82);
	cairo_fill(cr);

	const char *title = app->media_track_str[0] ? app->media_track_str : TR("暂无播放", "Nothing Playing");
	const char *player = app->media_player_name[0] ? app->media_player_name : "MPRIS";
	char pbuf[96];
	g_strlcpy(pbuf, player, sizeof(pbuf));
	for (char *p = pbuf; *p; p++) *p = (char)g_ascii_toupper(*p);
	v2_draw_text_ellip(cr, title, x + 13.0, y + h - 46.0, w - 26.0,
		"Bricolage Grotesque Bold 8.2", 0.98, 0.98, 0.98, 0.98, 0);
	v2_draw_text_ellip(cr, pbuf, x + 13.0, y + h - 26.0, w - 26.0,
		"JetBrainsMono Nerd Font 6.5", 0.66, 0.66, 0.66, 0.94, 0);
	cairo_restore(cr);
	cairo_rounded_rect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, r);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);
}

static void on_hub_media_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (app->media_panel_mode == 1) {
		di_draw_mixer_panel(cr, app, w, h);
		return;
	}
	if (app->media_panel_mode == 2) {
		di_draw_queue_panel(cr, app, w, h);
		return;
	}
	double margin = 20.0, top = 52.0, bottom = 18.0;
	double meter_w = 164.0, gap = 18.0, cover_w = 168.0;
	double content_h = fmax(140.0, (double)h - top - bottom);
	double meter_x = (double)w - margin - meter_w;
	double cover_x = margin;
	double col_x = cover_x + cover_w + gap;
	double col_w = fmax(140.0, meter_x - gap - col_x);

	di_draw_cover_card(cr, app, cover_x, top, cover_w, content_h, 18.0);

	const char *title = app->media_track_str[0] ? app->media_track_str : TR("暂无播放", "Nothing Playing");
	const char *artist = app->media_artist_str[0] ? app->media_artist_str : TR("未知艺术家", "Unknown artist");
	v2_draw_text_ellip(cr, title, col_x, top + 15.0, col_w, "Bricolage Grotesque Bold 14.5",
		0.96, 0.96, 0.96, 0.98, 0);
	v2_draw_text_ellip(cr, artist, col_x, top + 41.0, col_w, "Bricolage Grotesque 8.5",
		0.70, 0.70, 0.70, 0.94, 0);

	/* Visualiser and lyrics share the middle slot. */
	double slot_y = top + 108.0;
	if (app->show_lyrics) {
		di_draw_lyrics(cr, app, col_x, col_w, slot_y, 46.0);
	} else if (app->media_playing) {
		const int nbars = 32;
		const double bw = 4.0, sp = 4.0;
		double total = nbars * bw + (nbars - 1) * sp;
		double x0 = col_x + (col_w - total) * 0.5;
		int half = nbars / 2;
		for (int i = 0; i < nbars; i++) {
			int band = (i < half) ? (half - 1 - i) : (i - half);
			int bi = (band * (EQ_BARS - 1)) / (half - 1);
			double amp = clamp_d(app->eq_bars[bi], 0.0, 1.0);
			double bh = 3.0 + amp * 38.0;
			double bx = x0 + i * (bw + sp);
			cairo_rounded_rect(cr, bx, slot_y - bh * 0.5, bw, bh, bw * 0.5);
			double alpha = 0.28 + amp * 0.62;
			cairo_set_source_rgba(cr, 0.96, 0.96, 0.96, alpha);
			cairo_fill(cr);
		}
	}

	/* Seek bar + timestamps */
	double py = 208.0;
	bool len_known = app->media_len_sec > 1.0;
	double prog = len_known ? clamp_d(app->media_pos_sec / app->media_len_sec, 0.0, 1.0) : 0.0;
	cairo_rounded_rect(cr, col_x, py - 2.0, col_w, 4.0, 2.0);
	cairo_set_source_rgba(cr, 0.17, 0.17, 0.17, 0.96);
	cairo_fill(cr);
	if (len_known) {
		if (prog > 0.002) {
			cairo_rounded_rect(cr, col_x, py - 2.0, col_w * prog, 4.0, 2.0);
			cairo_set_source_rgba(cr, 0.93, 0.93, 0.93, 0.98);
			cairo_fill(cr);
		}
		cairo_arc(cr, col_x + col_w * prog, py, 5.5, 0.0, 2.0 * M_PI);
		cairo_set_source_rgba(cr, 0.98, 0.98, 0.98, 1.0);
		cairo_fill(cr);
	}
	char pos_b[32], len_b[32];
	snprintf(pos_b, sizeof(pos_b), "%02d:%02d",
		(int)app->media_pos_sec / 60, (int)app->media_pos_sec % 60);
	if (len_known)
		snprintf(len_b, sizeof(len_b), "%02d:%02d",
			(int)app->media_len_sec / 60, (int)app->media_len_sec % 60);
	else
		snprintf(len_b, sizeof(len_b), "--:--");
	v2_draw_text(cr, pos_b, col_x, py + 17.0, "JetBrainsMono Nerd Font 7",
		0.55, 0.55, 0.55, 0.94, 0);
	v2_draw_text(cr, len_b, col_x + col_w, py + 17.0, "JetBrainsMono Nerd Font 7",
		0.55, 0.55, 0.55, 0.94, 2);

	/* Right: 3-column 20-segment interactive vertical meters */
	di_draw_barmeters(cr, app, meter_x, top, meter_w, content_h);
}

/* ==========================================================================
 * Tab 2: Time Tools — Timer / Stopwatch / Focus / Alarm (greyscale redesign)
 *
 * Reference: time-tools.png / DynamicIsland.qml timeToolsPage. The outer
 * island card (rounded dark fill + border) is drawn by the parent, so this
 * page only paints its content on a transparent canvas.
 *
 * Geometry at 780x324 (content margins 40 / 18 / 16):
 *   header     y 18..38   title x40 (bold 14), status pill after it,
 *                         clock HH:MM:SS right-aligned at x740 (11, muted)
 *   divider    y 48       white alpha .12, x40..740
 *   stage      y 59..254  centred column:
 *     mode row  cy 83     icon 12px + tracked uppercase label 8px
 *     readout   y 102..170  MM:SS / HH:MM cell 8 gap 2 (stopwatch cell 6)
 *     LED rail  y 181..193  44 segments, gap 3, lit h12 / dim h5, r1.5
 *     controls  y 204..238  keys h34: presets 46w, steppers 34w,
 *                           primary 116w (white), reset 34w; gaps 6/7
 *   mode rail  y 264..308   4 equal cards, gap 7, radius 13 (current = white)
 *
 * Hit testing shares every rectangle with the draw path: the control row is
 * built by di_time_keys() and the rail cards by the same formula; the only
 * other hit areas are the header alert pill and the stage (dismiss alert).
 *
 * State: only existing bar_app fields are used (di_time_mode,
 * di_timer_running/total/rem/alert, di_sw_running/elapsed,
 * di_focus_running/total/rem, di_alarm_enabled/hour/min/last_fired_min,
 * di_alert_pulse). Stopwatch laps have no field in bar_app, so the last four
 * are kept in this block's file-scope statics and cleared on reset.
 * ========================================================================== */

/* Nerd Font (MDI) glyphs: clock, stopwatch, hourglass, alarm, pause, play,
 * bell, reset, flag, chevron-up, chevron-down. */
#define DI_TIME_ICON_TIMER     "\xF3\xB0\xA5\x94"
#define DI_TIME_ICON_STOPWATCH "\xF3\xB0\x94\x9B"
#define DI_TIME_ICON_FOCUS     "\xF3\xB0\x94\x9F"
#define DI_TIME_ICON_ALARM     "\xF3\xB0\x80\xA0"
#define DI_TIME_ICON_PAUSE     "\xF3\xB0\x8F\xA4"
#define DI_TIME_ICON_PLAY      "\xF3\xB0\x90\x8A"
#define DI_TIME_ICON_BELL      "\xF3\xB0\x82\x9B"
#define DI_TIME_ICON_RESET     "\xF3\xB0\x91\x90"
#define DI_TIME_ICON_LAP       "\xF3\xB0\x88\xBB"
#define DI_TIME_ICON_UP        "\xF3\xB0\x81\x9D"
#define DI_TIME_ICON_DOWN      "\xF3\xB0\x81\x85"

/* Pixel-accurate fonts: di_time_pango() pins Pango's resolution to 72 dpi so
 * 1pt == 1px and these sizes match the reference's font.pixelSize values. */
#define DI_TIME_F_TITLE      "Bricolage Grotesque Bold 14"
#define DI_TIME_F_PILL       "Bricolage Grotesque Bold 8"
#define DI_TIME_F_CLOCK      "Bricolage Grotesque Demi-Bold 11"
#define DI_TIME_F_MODE       "Bricolage Grotesque Bold 8"
#define DI_TIME_F_KEY        "Bricolage Grotesque Bold 9"
#define DI_TIME_F_PRIMARY    "Bricolage Grotesque Bold 10"
#define DI_TIME_F_RAIL_LABEL "Bricolage Grotesque Bold 7"
#define DI_TIME_F_RAIL_VALUE "Bricolage Grotesque Demi-Bold 11"
#define DI_TIME_F_LAP        "Bricolage Grotesque Demi-Bold 9"
#define DI_TIME_F_NOTE       "Bricolage Grotesque 9"
#define DI_TIME_F_ALERT      "Bricolage Grotesque Bold 10"

/* Greyscale palette (r == g == b everywhere; no hue accent on this page). */
#define DI_TIME_C_ON       0.933 /* white fill for active keys / current rail */
#define DI_TIME_C_TEXT     0.961
#define DI_TIME_C_SUB      0.757
#define DI_TIME_C_MUTED    0.573
#define DI_TIME_C_DARK     0.035 /* text on white fills */
#define DI_TIME_C_CHIP_A   0.080 /* dark key chip: white alpha .08 */
#define DI_TIME_C_BORDER_A 0.110
#define DI_TIME_C_LINE_A   0.120 /* divider / split lines: white alpha .12 */
#define DI_TIME_C_LED_A    0.100 /* unlit LED segments */

/* Stopwatch laps (newest first). The app state has no lap list; keeping it
 * local avoids touching struct bar_app. Cleared by the reset key. */
static double di_time_laps[4];
static int di_time_lap_count;

/* ------------------------------ text helpers ----------------------------- */

/* Pango layout at 72 dpi: font sizes are pixels, matching the reference QML. */
static PangoLayout *di_time_pango(cairo_t *cr, const char *txt, const char *font, double tracking) {
	PangoLayout *pl = pango_cairo_create_layout(cr);
	pango_cairo_context_set_resolution(pango_layout_get_context(pl), 72.0);
	PangoFontDescription *fd = pango_font_description_from_string(font);
	pango_layout_set_font_description(pl, fd);
	pango_font_description_free(fd);
	pango_layout_set_text(pl, txt ? txt : "", -1);
	if (tracking > 0.001) {
		PangoAttrList *attrs = pango_attr_list_new();
		pango_attr_list_insert(attrs,
			pango_attr_letter_spacing_new((int)lround(tracking * (double)PANGO_SCALE)));
		pango_layout_set_attributes(pl, attrs);
		pango_attr_list_unref(attrs);
	}
	return pl;
}

static double di_time_text_w(cairo_t *cr, const char *txt, const char *font, double tracking) {
	if (!txt || !txt[0]) return 0.0;
	PangoLayout *pl = di_time_pango(cr, txt, font, tracking);
	int pw = 0, ph = 0;
	pango_layout_get_pixel_size(pl, &pw, &ph);
	(void)ph;
	g_object_unref(pl);
	return (double)pw;
}

/* Measurement without an existing cairo_t (used by the click geometry). */
static double di_time_text_measure(const char *txt, const char *font, double tracking) {
	cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 8, 8);
	cairo_t *cr = cairo_create(surf);
	double w = di_time_text_w(cr, txt, font, tracking);
	cairo_destroy(cr);
	cairo_surface_destroy(surf);
	return w;
}

/* align: 0 left, 1 centre, 2 right; y is the vertical centre of the line. */
static void di_time_text_ellip(cairo_t *cr, const char *txt, double x, double y, double max_w,
		const char *font, double r, double g, double b, double a, int align, double tracking) {
	if (!txt || !txt[0]) return;
	PangoLayout *pl = di_time_pango(cr, txt, font, tracking);
	if (max_w > 10.0) {
		pango_layout_set_width(pl, (int)(max_w * (double)PANGO_SCALE));
		pango_layout_set_ellipsize(pl, PANGO_ELLIPSIZE_END);
		pango_layout_set_single_paragraph_mode(pl, TRUE);
	}
	int pw = 0, ph = 0;
	pango_layout_get_pixel_size(pl, &pw, &ph);
	double dx = x;
	if (align == 1) dx = x - (double)pw * 0.5;
	else if (align == 2) dx = x - (double)pw;
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_move_to(cr, dx, y - (double)ph * 0.5);
	pango_cairo_show_layout(cr, pl);
	g_object_unref(pl);
}

static void di_time_text(cairo_t *cr, const char *txt, double x, double y, const char *font,
		double r, double g, double b, double a, int align, double tracking) {
	di_time_text_ellip(cr, txt, x, y, 0.0, font, r, g, b, a, align, tracking);
}

/* Nerd Font glyphs overhang their Pango advance, so icons are centred by their
 * ink box (pango_layout_get_pixel_extents) rather than their logical box. */
static void di_time_icon_font(double size, char *buf, size_t n) {
	snprintf(buf, n, "JetBrainsMono Nerd Font %.0f", size);
}

static double di_time_icon_w(cairo_t *cr, const char *glyph, double size) {
	if (!glyph || !glyph[0]) return 0.0;
	char font[64];
	di_time_icon_font(size, font, sizeof(font));
	PangoLayout *pl = di_time_pango(cr, glyph, font, 0.0);
	PangoRectangle ink, logical;
	pango_layout_get_pixel_extents(pl, &ink, &logical);
	(void)logical;
	double w = (double)ink.width;
	g_object_unref(pl);
	return w;
}

static void di_time_icon(cairo_t *cr, const char *glyph, double cx, double cy, double size,
		double r, double g, double b, double a) {
	if (!glyph || !glyph[0]) return;
	char font[64];
	di_time_icon_font(size, font, sizeof(font));
	PangoLayout *pl = di_time_pango(cr, glyph, font, 0.0);
	PangoRectangle ink, logical;
	pango_layout_get_pixel_extents(pl, &ink, &logical);
	(void)logical;
	cairo_set_source_rgba(cr, r, g, b, a);
	cairo_move_to(cr, cx - ((double)ink.x + (double)ink.width * 0.5),
		cy - ((double)ink.y + (double)ink.height * 0.5));
	pango_cairo_show_layout(cr, pl);
	g_object_unref(pl);
}

/* Icon + label group, centred as a whole on (cx, cy). */
static void di_time_icon_text(cairo_t *cr, double cx, double cy,
		const char *glyph, double icon_size, double ir, double ig, double ib, double ia,
		const char *label, const char *font, double tracking, double gap,
		double lr, double lg, double lb, double la) {
	double iw = di_time_icon_w(cr, glyph, icon_size);
	double lw = di_time_text_w(cr, label, font, tracking);
	double total = iw + ((iw > 0.0 && lw > 0.0) ? gap : 0.0) + lw;
	double x = cx - total * 0.5;
	if (iw > 0.0) {
		di_time_icon(cr, glyph, x + iw * 0.5, cy, icon_size, ir, ig, ib, ia);
		x += iw + gap;
	}
	if (lw > 0.0) di_time_text(cr, label, x, cy, font, lr, lg, lb, la, 0, tracking);
}

/* ------------------------------ state helpers ----------------------------- */

static int di_time_clamp_mode(int mode) {
	return (mode >= 0 && mode <= 3) ? mode : 0;
}

static bool di_time_live(const struct bar_app *app, int mode) {
	if (mode == 0) return app->di_timer_running;
	if (mode == 1) return app->di_sw_running;
	if (mode == 2) return app->di_focus_running;
	return app->di_alarm_enabled;
}

static double di_time_sw_display(const struct bar_app *app);

/* "Mid-run": paused with work already behind it, so the primary key should
 * promise Resume rather than Start. */
static bool di_time_midrun(const struct bar_app *app, int mode) {
	if (mode == 0) {
		return !app->di_timer_running && app->di_timer_rem_sec > 0.1 &&
			app->di_timer_rem_sec < app->di_timer_total_sec - 0.05;
	}
	if (mode == 1) return !app->di_sw_running && di_time_sw_display(app) > 0.01;
	if (mode == 2) {
		return !app->di_focus_running && app->di_focus_rem_sec > 0.1 &&
			app->di_focus_rem_sec < app->di_focus_total_sec - 0.05;
	}
	return false;
}

static const char *di_time_status_text(const struct bar_app *app) {
	if (app->di_timer_alert) return TR("时间到", "TIME'S UP");
	int mode = di_time_clamp_mode(app->di_time_mode);
	if (mode == 3) return app->di_alarm_enabled ? TR("已开启", "On") : TR("已关闭", "Off");
	if (di_time_live(app, mode)) return TR("运行中", "Running");
	if (di_time_midrun(app, mode)) return TR("已暂停", "Paused");
	return TR("空闲", "Idle");
}

static bool di_time_pill_live(const struct bar_app *app) {
	if (app->di_timer_alert) return true;
	return di_time_live(app, di_time_clamp_mode(app->di_time_mode));
}

static const char *di_time_primary_label(const struct bar_app *app) {
	int mode = di_time_clamp_mode(app->di_time_mode);
	if (mode == 3) return app->di_alarm_enabled ? TR("关闭", "Disable") : TR("开启", "Enable");
	if (di_time_live(app, mode)) return TR("暂停", "Pause");
	if (di_time_midrun(app, mode)) return TR("继续", "Resume");
	return TR("开始", "Start");
}

static const char *di_time_primary_glyph(const struct bar_app *app) {
	int mode = di_time_clamp_mode(app->di_time_mode);
	if (mode == 3) return app->di_alarm_enabled ? DI_TIME_ICON_BELL : DI_TIME_ICON_PLAY;
	return di_time_live(app, mode) ? DI_TIME_ICON_PAUSE : DI_TIME_ICON_PLAY;
}

static const char *di_time_mode_label(int mode) {
	if (mode == 1) return TR("秒表", "STOPWATCH");
	if (mode == 2) return TR("专注", "FOCUS");
	if (mode == 3) return TR("闹钟", "ALARM");
	return TR("计时器", "TIMER");
}

static const char *di_time_mode_icon(int mode) {
	if (mode == 1) return DI_TIME_ICON_STOPWATCH;
	if (mode == 2) return DI_TIME_ICON_FOCUS;
	if (mode == 3) return DI_TIME_ICON_ALARM;
	return DI_TIME_ICON_TIMER;
}

/* Countdown clock: minutes may run past 99 (timer caps at 24h), hence %02d. */
static void di_time_format_clock(double seconds, char *buf, size_t n) {
	int s = (int)ceil(fmax(0.0, seconds));
	snprintf(buf, n, "%02d:%02d", s / 60, s % 60);
}

/* Stopwatch: mm:ss.cc, hundredths truncated like the reference. */
static void di_time_format_sw(double seconds, char *buf, size_t n) {
	double safe = fmax(0.0, seconds);
	int total_s = (int)floor(safe);
	int cs = (int)floor((safe - (double)total_s) * 100.0);
	if (cs > 99) cs = 99;
	if (cs < 0) cs = 0;
	snprintf(buf, n, "%02d:%02d.%02d", total_s / 60, total_s % 60, cs);
}

/* ------------------------------- geometry -------------------------------- */

typedef struct {
	double w, h;
	double pad_x, content_w;
	double header_cy;
	double div_y;
	double stage_top, stage_bot, stage_cy;
	double label_y;              /* centre of the mode row */
	double read_y, read_cell, read_gap, read_h;
	double led_y, led_h;
	double ctrl_y, ctrl_h;
	double rail_y, rail_h, rail_gap, rail_w, rail_card_w;
	double pill_x, pill_y, pill_w, pill_h;
	double alert_x, alert_y, alert_w, alert_h;
	int mode;
} di_time_geo;

/* Smooth stopwatch readout. The shared state machine advances
 * di_sw_elapsed_sec only once per second (on_status_tick), while the hub tick
 * repaints this page every frame. Anchor the display to the wall clock while
 * running so mm:ss.cc really ticks in hundredths; pause freezes the last shown
 * value and reset clears the anchor. Nothing outside this page reads the
 * stopwatch elapsed value, and the model still advances underneath. */
static double di_time_sw_base = 0.0;      /* elapsed at the anchor */
static gint64 di_time_sw_base_us = 0;     /* monotonic time of the anchor */
static bool di_time_sw_was_running = false;
static bool di_time_sw_valid = false;     /* anchor represents a live/paused run */
static double di_time_sw_last = 0.0;      /* last value shown while running */

static void di_time_sw_forget(void) {
	di_time_sw_base = 0.0;
	di_time_sw_base_us = 0;
	di_time_sw_was_running = false;
	di_time_sw_valid = false;
	di_time_sw_last = 0.0;
}

static double di_time_sw_display(const struct bar_app *app) {
	gint64 now = g_get_monotonic_time();
	double el = fmax(0.0, app->di_sw_elapsed_sec);
	if (app->di_sw_running) {
		if (!di_time_sw_was_running || !di_time_sw_valid) {
			/* First start uses the model value; a resume continues from
			 * where the paused display froze, so pausing never rewinds. */
			di_time_sw_base = di_time_sw_valid ? di_time_sw_last : el;
			di_time_sw_base_us = now;
			di_time_sw_valid = true;
		}
		di_time_sw_was_running = true;
		double dt = (double)(now - di_time_sw_base_us) * 1e-6;
		if (dt < 0.0) dt = 0.0;
		di_time_sw_last = di_time_sw_base + dt;
		return di_time_sw_last;
	}
	di_time_sw_was_running = false;
	if (di_time_sw_valid) return di_time_sw_last; /* paused: frozen */
	return el;
}

/* Stage readout + LED fraction + urgent (last 10 s) flag.
 * LED fills with elapsed progress, matching the reference:
 *   timer/focus  1 - rem/total
 *   stopwatch    (elapsed % 60) / 60
 *   alarm        1 - minutes-until-alarm / 1440
 */
static void di_time_readout(const struct bar_app *app, const di_time_geo *g,
		char *buf, size_t n, double *frac, bool *urgent) {
	int mode = g->mode;
	*urgent = false;
	if (mode == 0) {
		double rem = fmax(0.0, app->di_timer_rem_sec);
		double total = app->di_timer_total_sec;
		di_time_format_clock(rem, buf, n);
		*frac = (total > 0.1) ? 1.0 - clamp_d(rem / total, 0.0, 1.0) : 0.0;
		*urgent = app->di_timer_running && rem > 0.0 && rem <= 10.0;
	} else if (mode == 1) {
		double el = di_time_sw_display(app);
		di_time_format_sw(el, buf, n);
		*frac = clamp_d(fmod(el, 60.0) / 60.0, 0.0, 1.0);
	} else if (mode == 2) {
		double rem = fmax(0.0, app->di_focus_rem_sec);
		double total = app->di_focus_total_sec;
		di_time_format_clock(rem, buf, n);
		*frac = (total > 0.1) ? 1.0 - clamp_d(rem / total, 0.0, 1.0) : 0.0;
		*urgent = app->di_focus_running && rem > 0.0 && rem <= 10.0;
	} else {
		snprintf(buf, n, "%02d:%02d", app->di_alarm_hour, app->di_alarm_min);
		time_t now = time(NULL);
		struct tm tmv;
		localtime_r(&now, &tmv);
		int now_min = tmv.tm_hour * 60 + tmv.tm_min;
		int target = app->di_alarm_hour * 60 + app->di_alarm_min;
		int away = (target - now_min + 1440) % 1440;
		*frac = 1.0 - (double)away / 1440.0;
	}
}

static void di_time_rail_value(const struct bar_app *app, int mode, char *buf, size_t n) {
	if (mode == 0) di_time_format_clock(app->di_timer_rem_sec, buf, n);
	else if (mode == 1) di_time_format_sw(di_time_sw_display(app), buf, n);
	else if (mode == 2) di_time_format_clock(app->di_focus_rem_sec, buf, n);
	else snprintf(buf, n, "%02d:%02d", app->di_alarm_hour, app->di_alarm_min);
}

/* ------------------------------- geometry -------------------------------- */

static void di_time_geo_init(const struct bar_app *app, double w, double h, di_time_geo *g) {
	memset(g, 0, sizeof(*g));
	g->w = w;
	g->h = h;
	g->pad_x = (w >= 700.0) ? 40.0 : 24.0;
	g->content_w = w - 2.0 * g->pad_x;
	g->header_cy = 18.0 + 10.0;
	g->div_y = 18.0 + 20.0 + 10.0;
	g->rail_h = 44.0;
	g->rail_y = h - 16.0 - g->rail_h;
	g->rail_gap = 7.0;
	g->rail_w = g->content_w;
	g->rail_card_w = (g->rail_w - g->rail_gap * 3.0) / 4.0;
	g->stage_top = g->div_y + 11.0;
	g->stage_bot = g->rail_y - 10.0;
	g->stage_cy = (g->stage_top + g->stage_bot) * 0.5;
	g->mode = di_time_clamp_mode(app->di_time_mode);
	g->read_cell = (g->mode == 1) ? 6.0 : 8.0;
	g->read_gap = 2.0;
	g->read_h = 7.0 * g->read_cell + 6.0 * g->read_gap;
	g->led_h = 12.0;
	g->ctrl_h = 34.0;
	double content_h = 16.0 + 11.0 + g->read_h + 11.0 + g->led_h + 11.0 + g->ctrl_h;
	double top = g->stage_cy - content_h * 0.5;
	if (top < g->stage_top) top = g->stage_top;
	g->label_y = top + 8.5;
	g->read_y = top + 16.0 + 11.0;
	g->led_y = g->read_y + g->read_h + 11.0;
	g->ctrl_y = g->led_y + g->led_h + 11.0;

	/* Header pill follows the measured title width (reference: x84 for "Time"). */
	double title_w = di_time_text_measure(TR("时间", "Time"), DI_TIME_F_TITLE, 0.0);
	g->pill_x = g->pad_x + title_w + 10.0;
	g->pill_y = g->header_cy - 9.0;
	g->pill_h = 18.0;
	g->pill_w = di_time_text_measure(di_time_status_text(app), DI_TIME_F_PILL, 0.9) + 20.0;

	/* Grayscale completion banner, centred over the mode row. */
	g->alert_w = fmin(400.0, g->content_w);
	g->alert_x = (w - g->alert_w) * 0.5;
	g->alert_y = g->stage_top + 5.0;
	g->alert_h = 34.0;
}

/* ------------------------------ control keys ------------------------------ */

enum {
	DI_TK_PRESET = 1,
	DI_TK_STEP,
	DI_TK_LAP,
	DI_TK_PRIMARY,
	DI_TK_RESET
};

typedef struct {
	double x, y, w, h, r;
	int kind;
	int arg;              /* preset seconds, or step minutes for H/M keys */
	const char *glyph;    /* Nerd Font icon, may be NULL */
	const char *label;    /* text label, may be NULL */
	bool active;          /* white "on" appearance */
	bool primary;         /* main action */
} di_time_key;

static void di_time_key_add(di_time_key *out, int *n, int max, double x, double y,
		double w, double h, double r, int kind, int arg,
		const char *glyph, const char *label, bool active, bool primary) {
	if (*n >= max) return;
	di_time_key *k = &out[(*n)++];
	k->x = x; k->y = y; k->w = w; k->h = h; k->r = r;
	k->kind = kind; k->arg = arg; k->glyph = glyph; k->label = label;
	k->active = active; k->primary = primary;
}

/* Builds the control row for the active mode. Both draw and click call this,
 * so every rectangle that is painted is exactly the rectangle that responds. */
static int di_time_keys(const struct bar_app *app, const di_time_geo *g,
		di_time_key *out, int max) {
	int n = 0;
	double right = g->w - g->pad_x;
	double reset_x = right - 34.0;
	double primary_x = reset_x - 7.0 - 116.0;
	double extra_x = primary_x - 7.0 - 34.0;
	double y = g->ctrl_y;
	double h = g->ctrl_h;
	if (g->mode == 0) {
		static const int presets[4] = { 60, 300, 600, 1500 };
		static const char *plabels[4] = { "1m", "5m", "10m", "25m" };
		static const int deltas[4] = { 60, -60, 1, -1 };
		static const char *sglyphs[4] = {
			DI_TIME_ICON_UP, DI_TIME_ICON_DOWN, DI_TIME_ICON_UP, DI_TIME_ICON_DOWN
		};
		static const char *stags[4] = { "H", "H", "M", "M" };
		for (int i = 0; i < 4; i++) {
			bool act = fabs(app->di_timer_total_sec - (double)presets[i]) < 0.5;
			di_time_key_add(out, &n, max, g->pad_x + (double)i * 52.0, y, 46.0, h, 11.0,
				DI_TK_PRESET, presets[i], NULL, plabels[i], act, false);
		}
		for (int i = 0; i < 4; i++) {
			di_time_key_add(out, &n, max, g->pad_x + 215.0 + (double)i * 40.0, y, 34.0, h, 11.0,
				DI_TK_STEP, deltas[i], sglyphs[i], stags[i], false, false);
		}
	} else if (g->mode == 1) {
		di_time_key_add(out, &n, max, extra_x, y, 34.0, h, 11.0,
			DI_TK_LAP, 0, DI_TIME_ICON_LAP, NULL, false, false);
	} else if (g->mode == 2) {
		static const int presets[2] = { 1500, 300 };
		static const char *plabels[2] = { "25m", "5m" };
		for (int i = 0; i < 2; i++) {
			bool act = fabs(app->di_focus_total_sec - (double)presets[i]) < 0.5;
			di_time_key_add(out, &n, max, g->pad_x + (double)i * 52.0, y, 46.0, h, 11.0,
				DI_TK_PRESET, presets[i], NULL, plabels[i], act, false);
		}
	} else {
		static const int deltas[4] = { 60, -60, 1, -1 };
		static const char *sglyphs[4] = {
			DI_TIME_ICON_UP, DI_TIME_ICON_DOWN, DI_TIME_ICON_UP, DI_TIME_ICON_DOWN
		};
		static const char *stags[4] = { "H", "H", "M", "M" };
		for (int i = 0; i < 4; i++) {
			di_time_key_add(out, &n, max, g->pad_x + (double)i * 52.0, y, 46.0, h, 11.0,
				DI_TK_STEP, deltas[i], sglyphs[i], stags[i], false, false);
		}
	}
	di_time_key_add(out, &n, max, primary_x, y, 116.0, h, 12.0, DI_TK_PRIMARY, 0,
		di_time_primary_glyph(app), di_time_primary_label(app), true, true);
	di_time_key_add(out, &n, max, reset_x, y, 34.0, h, 11.0, DI_TK_RESET, 0,
		DI_TIME_ICON_RESET, NULL, false, false);
	return n;
}

static void di_time_draw_key(cairo_t *cr, const di_time_key *k) {
	bool on = k->primary || k->active;
	if (on) {
		cairo_rounded_rect(cr, k->x, k->y, k->w, k->h, k->r);
		cairo_set_source_rgba(cr, DI_TIME_C_ON, DI_TIME_C_ON, DI_TIME_C_ON, 1.0);
		cairo_fill(cr);
	} else {
		cairo_rounded_rect(cr, k->x, k->y, k->w, k->h, k->r);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, DI_TIME_C_CHIP_A);
		cairo_fill(cr);
	}
	cairo_rounded_rect(cr, k->x + 0.5, k->y + 0.5, k->w - 1.0, k->h - 1.0, k->r - 0.5);
	if (on) cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.98);
	else cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, DI_TIME_C_BORDER_A);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	double cx = k->x + k->w * 0.5;
	double cy = k->y + k->h * 0.5;
	if (k->primary) {
		di_time_icon_text(cr, cx, cy, k->glyph, 14.0,
			DI_TIME_C_DARK, DI_TIME_C_DARK, DI_TIME_C_DARK, 1.0,
			k->label, DI_TIME_F_PRIMARY, 0.0, 8.0,
			DI_TIME_C_DARK, DI_TIME_C_DARK, DI_TIME_C_DARK, 1.0);
	} else if (k->kind == DI_TK_STEP) {
		di_time_icon_text(cr, cx, cy, k->glyph, 12.0,
			DI_TIME_C_SUB, DI_TIME_C_SUB, DI_TIME_C_SUB, 0.98,
			k->label, DI_TIME_F_KEY, 0.0, 4.0,
			DI_TIME_C_SUB, DI_TIME_C_SUB, DI_TIME_C_SUB, 0.98);
	} else if (k->kind == DI_TK_PRESET) {
		double tc = on ? DI_TIME_C_DARK : DI_TIME_C_SUB;
		di_time_text(cr, k->label, cx, cy, DI_TIME_F_KEY, tc, tc, tc, 1.0, 1, 0.0);
	} else {
		di_time_icon(cr, k->glyph, cx, cy, 12.0,
			DI_TIME_C_SUB, DI_TIME_C_SUB, DI_TIME_C_SUB, 0.98);
	}
}

static void di_time_queue_redraw(struct bar_app *app) {
	if (app->hub_time_area) gtk_widget_queue_draw(app->hub_time_area);
	if (app->notch_pill_area) gtk_widget_queue_draw(app->notch_pill_area);
}

/* -------------------------------- drawing --------------------------------- */

static void on_hub_time_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	if (!app || w <= 0 || h <= 0) return;

	di_time_geo g;
	di_time_geo_init(app, (double)w, (double)h, &g);
	bool alert = app->di_timer_alert;
	double pulse = 0.5 + 0.5 * sin(app->di_alert_pulse);
	time_t now = time(NULL);
	struct tm tmv;
	localtime_r(&now, &tmv);

	/* ---------------------------------------------------------------- header */
	di_time_text(cr, TR("时间", "Time"), g.pad_x, g.header_cy, DI_TIME_F_TITLE,
		DI_TIME_C_TEXT, DI_TIME_C_TEXT, DI_TIME_C_TEXT, 1.0, 0, 0.0);

	/* Status pill: white outline + faint white fill while live, muted when
	 * resting; the alert state is a pulsing white pill (no hue). */
	bool live = di_time_pill_live(app);
	if (alert) {
		cairo_rounded_rect(cr, g.pill_x, g.pill_y, g.pill_w, g.pill_h, 9.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.70 + 0.30 * pulse);
		cairo_fill(cr);
		cairo_rounded_rect(cr, g.pill_x + 0.5, g.pill_y + 0.5, g.pill_w - 1.0, g.pill_h - 1.0, 8.5);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.85 + 0.15 * pulse);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
	} else if (live) {
		cairo_rounded_rect(cr, g.pill_x, g.pill_y, g.pill_w, g.pill_h, 9.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.14);
		cairo_fill(cr);
		cairo_rounded_rect(cr, g.pill_x + 0.5, g.pill_y + 0.5, g.pill_w - 1.0, g.pill_h - 1.0, 8.5);
		cairo_set_source_rgba(cr, DI_TIME_C_TEXT, DI_TIME_C_TEXT, DI_TIME_C_TEXT, 0.92);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
	} else {
		cairo_rounded_rect(cr, g.pill_x + 0.5, g.pill_y + 0.5, g.pill_w - 1.0, g.pill_h - 1.0, 8.5);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.14);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
	}
	double pill_tc = alert ? DI_TIME_C_DARK : (live ? DI_TIME_C_TEXT : DI_TIME_C_MUTED);
	di_time_text(cr, di_time_status_text(app), g.pill_x + g.pill_w * 0.5, g.header_cy,
		DI_TIME_F_PILL, pill_tc, pill_tc, pill_tc, alert ? 1.0 : 0.98, 1, 0.9);

	char clock_str[16];
	snprintf(clock_str, sizeof(clock_str), "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
	di_time_text(cr, clock_str, (double)w - g.pad_x, g.header_cy, DI_TIME_F_CLOCK,
		DI_TIME_C_MUTED, DI_TIME_C_MUTED, DI_TIME_C_MUTED, 0.98, 2, 0.8);

	/* 1px divider (white alpha .12). */
	cairo_rectangle(cr, g.pad_x, g.div_y, g.content_w, 1.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, DI_TIME_C_LINE_A);
	cairo_fill(cr);

	/* ----------------------------------------------------------------- stage */
	char disp[32];
	double frac = 0.0;
	bool urgent = false;
	di_time_readout(app, &g, disp, sizeof(disp), &frac, &urgent);

	/* Mode row: icon + tracked uppercase label. Hidden while the alert banner
	 * sits on this row so the two never print over each other. */
	if (!alert) {
		bool mode_live = di_time_live(app, g.mode);
		double icon_c = mode_live ? 0.94 : 0.62;
		di_time_icon_text(cr, (double)w * 0.5 - 1.5, g.label_y,
			di_time_mode_icon(g.mode), 13.0, icon_c, icon_c, icon_c, 0.98,
			di_time_mode_label(g.mode), DI_TIME_F_MODE, 1.6, 8.0,
			DI_TIME_C_MUTED, DI_TIME_C_MUTED, DI_TIME_C_MUTED, 0.98);
	}

	/* 5x7 pixel readout with a faint dormant grid. The last ten seconds of a
	 * running countdown breathe in greyscale instead of lighting up a hue. */
	double read_a = urgent ? (0.62 + 0.38 * fabs(sin(app->di_alert_pulse))) : 0.98;
	di_draw_px_text(cr, (double)w * 0.5, g.read_y, disp, g.read_cell, g.read_gap, 1, true,
		DI_TIME_C_TEXT, DI_TIME_C_TEXT, DI_TIME_C_TEXT, read_a, 1);

	/* 44-segment LED progress rail. Lit cells are 12px tall; unlit cells sit
	 * as 5px stubs centred in the same 12px track. */
	const int segs = 44;
	const double seg_gap = 3.0;
	double seg_w = (g.content_w - seg_gap * (double)(segs - 1)) / (double)segs;
	int lit = (int)floor(clamp_d(frac, 0.0, 1.0) * (double)segs + 1e-9);
	if (lit < 0) lit = 0;
	if (lit > segs) lit = segs;
	for (int i = 0; i < segs; i++) {
		double sx = g.pad_x + (double)i * (seg_w + seg_gap);
		bool on = i < lit;
		double sh = on ? g.led_h : 5.0;
		double sy = g.led_y + (g.led_h - sh) * 0.5;
		cairo_rounded_rect(cr, sx, sy, seg_w, sh, 1.5);
		if (on) cairo_set_source_rgba(cr, DI_TIME_C_TEXT, DI_TIME_C_TEXT, DI_TIME_C_TEXT, 0.98);
		else cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, DI_TIME_C_LED_A);
		cairo_fill(cr);
	}

	/* Control row: same geometry for painting and hit testing. */
	di_time_key keys[12];
	int nkeys = di_time_keys(app, &g, keys, 12);
	if (g.mode == 0) {
		cairo_rectangle(cr, g.pad_x + 208.0, g.ctrl_y + 8.0, 1.0, 18.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, DI_TIME_C_LINE_A);
		cairo_fill(cr);
	}
	for (int i = 0; i < nkeys; i++) di_time_draw_key(cr, &keys[i]);

	/* Stopwatch: last four laps, newest first, or a muted hint when empty. */
	if (g.mode == 1) {
		if (di_time_lap_count <= 0) {
			di_time_text(cr, TR("暂无圈", "No laps yet"), g.pad_x,
				g.ctrl_y + g.ctrl_h * 0.5, DI_TIME_F_NOTE,
				DI_TIME_C_MUTED, DI_TIME_C_MUTED, DI_TIME_C_MUTED, 0.98, 0, 0.0);
		} else {
			for (int i = 0; i < di_time_lap_count && i < 4; i++) {
				double lx = g.pad_x + (double)i * 70.0;
				double ly = g.ctrl_y + 4.0;
				cairo_rounded_rect(cr, lx, ly, 64.0, 26.0, 8.0);
				cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
				cairo_fill(cr);
				cairo_rounded_rect(cr, lx + 0.5, ly + 0.5, 63.0, 25.0, 7.5);
				cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
				cairo_set_line_width(cr, 1.0);
				cairo_stroke(cr);
				char lbuf[32];
				di_time_format_sw(di_time_laps[i], lbuf, sizeof(lbuf));
				double la = (i == 0) ? 0.98 : 0.55;
				di_time_text(cr, lbuf, lx + 32.0, ly + 13.0, DI_TIME_F_LAP,
					DI_TIME_C_SUB, DI_TIME_C_SUB, DI_TIME_C_SUB, la, 1, 0.0);
			}
		}
	}

	/* Alert banner: grayscale pulse over the mode row; the readout stays
	 * visible underneath so the user can see which tool fired. */
	if (alert) {
		cairo_rounded_rect(cr, g.alert_x, g.alert_y, g.alert_w, g.alert_h, 12.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.12 + 0.10 * pulse);
		cairo_fill(cr);
		cairo_rounded_rect(cr, g.alert_x + 0.5, g.alert_y + 0.5, g.alert_w - 1.0, g.alert_h - 1.0, 11.5);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.40 + 0.50 * pulse);
		cairo_set_line_width(cr, 1.2);
		cairo_stroke(cr);
		double ta = 0.78 + 0.22 * pulse;
		di_time_icon_text(cr, (double)w * 0.5, g.alert_y + g.alert_h * 0.5,
			DI_TIME_ICON_BELL, 14.0,
			DI_TIME_C_TEXT, DI_TIME_C_TEXT, DI_TIME_C_TEXT, ta,
			TR("时间到 · 点击关闭", "TIME'S UP · TAP TO DISMISS"), DI_TIME_F_ALERT, 1.2, 8.0,
			DI_TIME_C_TEXT, DI_TIME_C_TEXT, DI_TIME_C_TEXT, ta);
	}

	/* ------------------------------------------------------------- mode rail */
	for (int i = 0; i < 4; i++) {
		double cx0 = g.pad_x + (double)i * (g.rail_card_w + g.rail_gap);
		bool cur = (i == g.mode);
		bool rlive = di_time_live(app, i);
		cairo_rounded_rect(cr, cx0, g.rail_y, g.rail_card_w, g.rail_h, 13.0);
		if (cur) cairo_set_source_rgba(cr, DI_TIME_C_ON, DI_TIME_C_ON, DI_TIME_C_ON, 1.0);
		else cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
		cairo_fill(cr);
		cairo_rounded_rect(cr, cx0 + 0.5, g.rail_y + 0.5, g.rail_card_w - 1.0, g.rail_h - 1.0, 12.5);
		if (cur) cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.98);
		else cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);

		double ic = cur ? DI_TIME_C_DARK : DI_TIME_C_SUB;
		di_time_icon(cr, di_time_mode_icon(i), cx0 + 16.5, g.rail_y + 21.5, 14.0,
			ic, ic, ic, 0.98);
		double lr = cur ? DI_TIME_C_DARK : DI_TIME_C_MUTED;
		di_time_text(cr, di_time_mode_label(i), cx0 + 31.0, g.rail_y + 14.0,
			DI_TIME_F_RAIL_LABEL, lr, lr, lr, 0.98, 0, 1.0);
		char vbuf[32];
		di_time_rail_value(app, i, vbuf, sizeof(vbuf));
		double vr = cur ? DI_TIME_C_DARK : DI_TIME_C_SUB;
		di_time_text_ellip(cr, vbuf, cx0 + 31.0, g.rail_y + 26.0,
			g.rail_card_w - 31.0 - 28.0, DI_TIME_F_RAIL_VALUE,
			vr, vr, vr, 0.98, 0, 0.0);

		if (rlive) {
			double da = 0.45 + 0.55 * fabs(sin(app->di_alert_pulse));
			double dr = cur ? DI_TIME_C_DARK : 0.94;
			cairo_arc(cr, cx0 + g.rail_card_w - 14.5, g.rail_y + 22.0, 3.5, 0.0, 2.0 * M_PI);
			cairo_set_source_rgba(cr, dr, dr, dr, da);
			cairo_fill(cr);
		}
	}
}

/* ------------------------------ click handling ----------------------------- */

static void on_hub_time_clicked(GtkGestureClick *gesture, int n_press, double x, double y, gpointer data) {
	(void)gesture;
	(void)n_press;
	struct bar_app *app = data;
	if (!app || !app->hub_time_area) return;
	double w = (double)gtk_widget_get_width(app->hub_time_area);
	double h = (double)gtk_widget_get_height(app->hub_time_area);
	if (w < 40.0 || h < 40.0) return;

	di_time_geo g;
	di_time_geo_init(app, w, h, &g);

	/* Alert dismissal: the header alert pill or anywhere on the stage. */
	if (app->di_timer_alert) {
		bool pill_hit = (x >= g.pill_x && x <= g.pill_x + g.pill_w &&
			y >= g.pill_y && y <= g.pill_y + g.pill_h);
		bool stage_hit = (y >= g.div_y && y < g.rail_y);
		if (pill_hit || stage_hit) {
			app->di_timer_alert = false;
			di_time_queue_redraw(app);
			return;
		}
	}

	/* Mode rail: exact card rectangles (gaps are inert, like the reference). */
	if (y >= g.rail_y && y <= g.rail_y + g.rail_h) {
		for (int i = 0; i < 4; i++) {
			double cx0 = g.pad_x + (double)i * (g.rail_card_w + g.rail_gap);
			if (x >= cx0 && x <= cx0 + g.rail_card_w) {
				if (app->di_time_mode != i) {
					app->di_time_mode = i;
					di_time_queue_redraw(app);
				}
				return;
			}
		}
	}

	/* Control keys: identical rectangles to di_time_draw_key(). */
	di_time_key keys[12];
	int nkeys = di_time_keys(app, &g, keys, 12);
	for (int i = 0; i < nkeys; i++) {
		const di_time_key *k = &keys[i];
		if (x < k->x || x > k->x + k->w || y < k->y || y > k->y + k->h) continue;
		int mode = g.mode;
		switch (k->kind) {
		case DI_TK_PRESET:
			if (mode == 0) {
				app->di_timer_total_sec = (double)k->arg;
				app->di_timer_rem_sec = (double)k->arg;
				app->di_timer_running = false;
				app->di_timer_alert = false;
			} else if (mode == 2) {
				app->di_focus_total_sec = (double)k->arg;
				app->di_focus_rem_sec = (double)k->arg;
				app->di_focus_running = false;
				app->di_timer_alert = false;
			}
			break;
		case DI_TK_STEP:
			if (mode == 0) {
				int cur = (int)lround(app->di_timer_total_sec / 60.0);
				int nxt = cur + k->arg;
				if (nxt < 1) nxt = 1;
				if (nxt > 1440) nxt = 1440;
				app->di_timer_total_sec = (double)nxt * 60.0;
				app->di_timer_rem_sec = app->di_timer_total_sec;
				app->di_timer_running = false;
				app->di_timer_alert = false;
			} else {
				int total = (app->di_alarm_hour * 60 + app->di_alarm_min + k->arg + 1440) % 1440;
				app->di_alarm_hour = total / 60;
				app->di_alarm_min = total % 60;
				app->di_alarm_last_fired_min = -1;
			}
			break;
		case DI_TK_LAP: {
			double lap_now = di_time_sw_display(app);
			if (lap_now > 0.01) {
				for (int j = 3; j > 0; j--) di_time_laps[j] = di_time_laps[j - 1];
				di_time_laps[0] = lap_now;
				if (di_time_lap_count < 4) di_time_lap_count++;
			}
			break;
		}
		case DI_TK_PRIMARY:
			if (mode == 0) {
				if (app->di_timer_rem_sec <= 0.1) app->di_timer_rem_sec = app->di_timer_total_sec;
				app->di_timer_running = !app->di_timer_running;
				app->di_timer_alert = false;
			} else if (mode == 1) {
				app->di_sw_running = !app->di_sw_running;
				/* Anchor a fresh/resumed run at the click instant; pausing
				 * leaves the last displayed value frozen. */
				if (app->di_sw_running) (void)di_time_sw_display(app);
			} else if (mode == 2) {
				if (app->di_focus_rem_sec <= 0.1) app->di_focus_rem_sec = app->di_focus_total_sec;
				app->di_focus_running = !app->di_focus_running;
				app->di_timer_alert = false;
			} else {
				app->di_alarm_enabled = !app->di_alarm_enabled;
				app->di_alarm_last_fired_min = -1;
				app->di_timer_alert = false;
			}
			break;
		case DI_TK_RESET:
			if (mode == 0) {
				app->di_timer_running = false;
				app->di_timer_rem_sec = app->di_timer_total_sec;
				app->di_timer_alert = false;
			} else if (mode == 1) {
				app->di_sw_running = false;
				app->di_sw_elapsed_sec = 0.0;
				di_time_sw_forget();
				di_time_lap_count = 0;
				for (int j = 0; j < 4; j++) di_time_laps[j] = 0.0;
			} else if (mode == 2) {
				app->di_focus_running = false;
				app->di_focus_rem_sec = app->di_focus_total_sec;
				app->di_timer_alert = false;
			} else {
				app->di_alarm_enabled = false;
				app->di_alarm_last_fired_min = -1;
				app->di_timer_alert = false;
			}
			break;
		default:
			break;
		}
		di_time_queue_redraw(app);
		return;
	}
}

/* Helper: OLED horizontal segmented LED bar */
static void di_draw_seg_hbar(cairo_t *cr, double x, double y, double w, double h,
		int segs, double frac, double r, double g, double b) {
	if (segs < 2 || w < 10.0) return;
	double gap = 3.0;
	double sw = (w - (segs - 1) * gap) / (double)segs;
	if (sw < 2.0) { gap = 1.5; sw = (w - (segs - 1) * gap) / (double)segs; }
	int lit = (int)lround(clamp_d(frac, 0.0, 1.0) * segs);
	if (frac > 0.01 && lit < 1) lit = 1;
	double rad = fmin(2.2, h * 0.42);
	for (int i = 0; i < segs; i++) {
		double sx = x + i * (sw + gap);
		cairo_rounded_rect(cr, sx, y, sw, h, rad);
		if (i < lit) {
			cairo_set_source_rgba(cr, r, g, b, 0.95);
		} else {
			cairo_set_source_rgba(cr, 0.165, 0.165, 0.185, 0.95);
		}
		cairo_fill(cr);
	}
}

/* Tab 3: Overhauled OLED Dot-Matrix Performance Monitor */
static void on_hub_perf_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;
	double gap = 10.0;
	double hw = ((double)w - gap) * 0.5;
	double top_h = 122.0;

	/* --- CPU Card --- */
	cairo_rounded_rect(cr, 0.0, 0.0, hw, top_h, 20.0);
	cairo_set_source_rgba(cr, 0.068, 0.068, 0.078, 0.96);
	cairo_fill(cr);
	cairo_rounded_rect(cr, 0.5, 0.5, hw - 1.0, top_h - 1.0, 20.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.075);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	v2_draw_text(cr, "CPU", 20.0, 26.0, "JetBrainsMono Nerd Font Bold 13", 0.96, 0.96, 0.98, 0.98, 0);
	char cbuf[48];
	snprintf(cbuf, sizeof(cbuf), app->has_temp ? "%.0f°C" : "--°C", app->temp_c);
	cairo_rounded_rect(cr, 62.0, 15.0, 48.0, 22.0, 8.0);
	cairo_set_source_rgba(cr, 0.14, 0.14, 0.16, 0.95);
	cairo_fill(cr);
	v2_draw_text(cr, cbuf, 86.0, 26.0, "JetBrainsMono Nerd Font Bold 10.5",
		app->temp_c >= 75.0 ? 0.96 : 0.36,
		app->temp_c >= 75.0 ? 0.44 : 0.90,
		app->temp_c >= 75.0 ? 0.36 : 0.62, 0.98, 1);

	v2_draw_text_ellip(cr, app->cpu_model[0] ? app->cpu_model : "Processor",
		20.0, 52.0, hw - 134.0, "Bricolage Grotesque 10.5", 0.54, 0.54, 0.60, 0.92, 0);

	snprintf(cbuf, sizeof(cbuf), "%02.0f%%", clamp_d(app->cpu_pct, 0.0, 99.0));
	di_draw_px_text(cr, hw - 18.0, 22.0, cbuf, 4.2, 1.4, 1, true, 0.96, 0.96, 0.98, 0.98, 2);

	di_draw_seg_hbar(cr, 20.0, top_h - 28.0, hw - 40.0, 10.0, 24,
		app->cpu_pct / 100.0,
		app->cpu_pct > 80.0 ? 0.96 : 0.94,
		app->cpu_pct > 80.0 ? 0.62 : 0.94,
		app->cpu_pct > 80.0 ? 0.24 : 0.97);

	/* --- GPU Card --- */
	double gx = hw + gap;
	cairo_rounded_rect(cr, gx, 0.0, hw, top_h, 20.0);
	cairo_set_source_rgba(cr, 0.068, 0.068, 0.078, 0.96);
	cairo_fill(cr);
	cairo_rounded_rect(cr, gx + 0.5, 0.5, hw - 1.0, top_h - 1.0, 20.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.075);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	v2_draw_text(cr, "GPU", gx + 20.0, 26.0, "JetBrainsMono Nerd Font Bold 13", 0.96, 0.96, 0.98, 0.98, 0);
	v2_draw_text_ellip(cr, app->gpu_name[0] ? app->gpu_name : "Graphics",
		gx + 20.0, 52.0, hw - 134.0, "Bricolage Grotesque 10.5", 0.54, 0.54, 0.60, 0.92, 0);

	snprintf(cbuf, sizeof(cbuf), "%02.0f%%", clamp_d(app->gpu_pct, 0.0, 99.0));
	di_draw_px_text(cr, gx + hw - 18.0, 22.0, cbuf, 4.2, 1.4, 1, true, 0.96, 0.96, 0.98, 0.98, 2);

	di_draw_seg_hbar(cr, gx + 20.0, top_h - 28.0, hw - 40.0, 10.0, 24,
		app->gpu_pct / 100.0, 0.94, 0.94, 0.97);

	/* --- Bottom Row: Storage | Network Sparkline | Memory --- */
	double by = top_h + gap;
	double bh = fmax(120.0, (double)h - by);
	double sw = ((double)w - 2.0 * gap) * 0.29;
	double nw = ((double)w - 2.0 * gap) * 0.42;
	double mw = (double)w - 2.0 * gap - sw - nw;

	/* Storage Card */
	cairo_rounded_rect(cr, 0.0, by, sw, bh, 20.0);
	cairo_set_source_rgba(cr, 0.068, 0.068, 0.078, 0.96);
	cairo_fill(cr);
	cairo_rounded_rect(cr, 0.5, by + 0.5, sw - 1.0, bh - 1.0, 20.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.075);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	v2_draw_text(cr, TR("存储", "STORAGE"), 18.0, by + 24.0, "JetBrainsMono Nerd Font Bold 11.5", 0.58, 0.58, 0.64, 0.95, 0);
	snprintf(cbuf, sizeof(cbuf), "%02.0f%%", clamp_d(app->disk_pct, 0.0, 99.0));
	di_draw_px_text(cr, sw * 0.5, by + bh * 0.34, cbuf, 4.8, 1.5, 1, true, 0.96, 0.96, 0.98, 0.98, 1);
	di_draw_seg_hbar(cr, 18.0, by + bh - 54.0, sw - 36.0, 8.0, 16, app->disk_pct / 100.0, 0.94, 0.94, 0.97);
	snprintf(cbuf, sizeof(cbuf), "%.1f / %.1f GB", app->disk_used_gb, app->disk_total_gb);
	v2_draw_text_ellip(cr, cbuf, sw * 0.5, by + bh - 24.0, sw - 24.0,
		"JetBrainsMono Nerd Font 10.5", 0.58, 0.58, 0.64, 0.95, 1);

	/* Network Sparkline Card */
	double nx = sw + gap;
	cairo_rounded_rect(cr, nx, by, nw, bh, 20.0);
	cairo_set_source_rgba(cr, 0.068, 0.068, 0.078, 0.96);
	cairo_fill(cr);
	cairo_rounded_rect(cr, nx + 0.5, by + 0.5, nw - 1.0, bh - 1.0, 20.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.075);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	v2_draw_text(cr, TR("网络流量", "NETWORK"), nx + 18.0, by + 24.0, "JetBrainsMono Nerd Font Bold 11.5", 0.58, 0.58, 0.64, 0.95, 0);
	bool net_active = (app->net_rx_kbs + app->net_tx_kbs) > 0.5;
	cairo_arc(cr, nx + nw - 20.0, by + 24.0, 3.5, 0.0, 2.0 * M_PI);
	cairo_set_source_rgba(cr, net_active ? 0.30 : 0.35, net_active ? 0.92 : 0.35, net_active ? 0.62 : 0.40, 0.95);
	cairo_fill(cr);

	double mx = 64.0;
	for (int i = 0; i < 32; i++) if (app->net_rx_hist[i] > mx) mx = app->net_rx_hist[i];
	double sx0 = nx + 18.0, sxw = nw - 36.0, sy0 = by + 44.0, syh = bh - 104.0;
	if (syh < 32.0) syh = 32.0;

	/* Subtle baseline grid */
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
	cairo_set_line_width(cr, 1.0);
	for (int g = 0; g <= 2; g++) {
		double gy = sy0 + syh * (g * 0.5);
		cairo_move_to(cr, sx0, gy);
		cairo_line_to(cr, sx0 + sxw, gy);
		cairo_stroke(cr);
	}

	/* Filled gradient area under sparkline */
	cairo_new_path(cr);
	for (int i = 0; i < 32; i++) {
		double px = sx0 + (sxw * i) / 31.0;
		double py = sy0 + syh * (1.0 - clamp_d(app->net_rx_hist[i] / mx, 0.0, 1.0));
		if (i == 0) cairo_move_to(cr, px, py);
		else cairo_line_to(cr, px, py);
	}
	cairo_line_to(cr, sx0 + sxw, sy0 + syh);
	cairo_line_to(cr, sx0, sy0 + syh);
	cairo_close_path(cr);
	cairo_pattern_t *ng = cairo_pattern_create_linear(0.0, sy0, 0.0, sy0 + syh);
	cairo_pattern_add_color_stop_rgba(ng, 0.0, 0.96, 0.96, 0.98, 0.24);
	cairo_pattern_add_color_stop_rgba(ng, 1.0, 0.96, 0.96, 0.98, 0.0);
	cairo_set_source(cr, ng);
	cairo_fill(cr);
	cairo_pattern_destroy(ng);

	/* Crisp OLED white sparkline stroke */
	cairo_new_path(cr);
	for (int i = 0; i < 32; i++) {
		double px = sx0 + (sxw * i) / 31.0;
		double py = sy0 + syh * (1.0 - clamp_d(app->net_rx_hist[i] / mx, 0.0, 1.0));
		if (i == 0) cairo_move_to(cr, px, py);
		else cairo_line_to(cr, px, py);
	}
	cairo_set_source_rgba(cr, 0.96, 0.96, 0.98, 0.96);
	cairo_set_line_width(cr, 1.8);
	cairo_stroke(cr);

	char nbuf[64];
	snprintf(nbuf, sizeof(nbuf), "↓ %.1f KB/s", app->net_rx_kbs);
	v2_draw_text(cr, nbuf, nx + 18.0, by + bh - 42.0, "JetBrainsMono Nerd Font Bold 10.5", 0.92, 0.92, 0.96, 0.96, 0);
	snprintf(nbuf, sizeof(nbuf), "↑ %.1f KB/s", app->net_tx_kbs);
	v2_draw_text(cr, nbuf, nx + 18.0, by + bh - 22.0, "JetBrainsMono Nerd Font 10.5", 0.56, 0.56, 0.62, 0.95, 0);
	snprintf(nbuf, sizeof(nbuf), "↓%.1fG ↑%.1fG", app->net_total_rx_gb, app->net_total_tx_gb);
	v2_draw_text(cr, nbuf, nx + nw - 18.0, by + bh - 22.0, "JetBrainsMono Nerd Font 10", 0.50, 0.50, 0.56, 0.92, 2);

	/* Memory Card */
	double memx = nx + nw + gap;
	cairo_rounded_rect(cr, memx, by, mw, bh, 20.0);
	cairo_set_source_rgba(cr, 0.068, 0.068, 0.078, 0.96);
	cairo_fill(cr);
	cairo_rounded_rect(cr, memx + 0.5, by + 0.5, mw - 1.0, bh - 1.0, 20.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.075);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	v2_draw_text(cr, TR("内存", "MEMORY"), memx + 18.0, by + 24.0, "JetBrainsMono Nerd Font Bold 11.5", 0.58, 0.58, 0.64, 0.95, 0);
	snprintf(cbuf, sizeof(cbuf), "%02.0f%%", clamp_d(app->ram_pct, 0.0, 99.0));
	di_draw_px_text(cr, memx + mw * 0.5, by + bh * 0.34, cbuf, 4.8, 1.5, 1, true, 0.96, 0.96, 0.98, 0.98, 1);
	di_draw_seg_hbar(cr, memx + 18.0, by + bh - 54.0, mw - 36.0, 8.0, 16, app->ram_pct / 100.0, 0.94, 0.94, 0.97);
	snprintf(cbuf, sizeof(cbuf), "%.1f / %.1f GB", app->ram_gb, app->ram_total_gb);
	v2_draw_text_ellip(cr, cbuf, memx + mw * 0.5, by + bh - 24.0, mw - 24.0,
		"JetBrainsMono Nerd Font 10.5", 0.58, 0.58, 0.64, 0.95, 1);
}

/* Tab 4: Overhauled OLED Dot-Matrix Weather */
static void on_hub_weather_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
	(void)area;
	struct bar_app *app = data;

	cairo_rounded_rect(cr, 0.0, 0.0, (double)w, (double)h, 20.0);
	cairo_set_source_rgba(cr, 0.068, 0.068, 0.078, 0.96);
	cairo_fill(cr);
	cairo_rounded_rect(cr, 0.5, 0.5, (double)w - 1.0, (double)h - 1.0, 20.0);
	cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.075);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);

	/* Giant Pixel-Art Temperature on Top-Left */
	char buf[64];
	if (app->weather_loaded) snprintf(buf, sizeof(buf), "%dC", app->weather_temp_c);
	else snprintf(buf, sizeof(buf), "--C");
	di_draw_px_text(cr, 28.0, 28.0, buf, 7.6, 2.2, 1, true, 0.96, 0.96, 0.98, 0.98, 0);

	v2_draw_text_ellip(cr, app->weather_city[0] ? app->weather_city : TR("当前位置", "Local Weather"),
		28.0, 114.0, 250.0, "Bricolage Grotesque Bold 14", 0.94, 0.94, 0.98, 0.96, 0);
	v2_draw_text_ellip(cr, app->weather_desc[0] ? app->weather_desc : TR("联网后自动获取天气", "Connect to load weather"),
		28.0, 138.0, 250.0, "Bricolage Grotesque 11.5", 0.56, 0.56, 0.62, 0.94, 0);

	/* 4 Minimalist OLED Metric Tiles on Top-Right */
	const char *ml[4] = { TR("体感", "FEELS"), TR("湿度", "HUMID"), TR("风速", "WIND"), TR("降雨", "RAIN") };
	char mv[4][24];
	snprintf(mv[0], 24, "%d°", app->weather_loaded ? app->weather_feels_c : 0);
	snprintf(mv[1], 24, "%d%%", app->weather_loaded ? app->weather_humid : 0);
	snprintf(mv[2], 24, "%dkm", app->weather_loaded ? app->weather_wind_kmh : 0);
	snprintf(mv[3], 24, "%d%%", app->weather_loaded ? app->weather_rain_pct : 0);
	double mf[4] = {
		clamp_d((app->weather_feels_c + 10.0) / 50.0, 0.1, 1.0),
		clamp_d(app->weather_humid / 100.0, 0.0, 1.0),
		clamp_d(app->weather_wind_kmh / 50.0, 0.0, 1.0),
		clamp_d(app->weather_rain_pct / 100.0, 0.0, 1.0)
	};
	double m_w = 82.0, m_h = 98.0, m_gap = 8.0;
	double m_x0 = (double)w - 22.0 - (4.0 * m_w + 3.0 * m_gap);
	double m_y = 26.0;
	for (int i = 0; i < 4; i++) {
		double cx = m_x0 + i * (m_w + m_gap);
		cairo_rounded_rect(cr, cx, m_y, m_w, m_h, 14.0);
		cairo_set_source_rgba(cr, 0.105, 0.105, 0.120, 0.95);
		cairo_fill(cr);
		v2_draw_text(cr, ml[i], cx + m_w * 0.5, m_y + 20.0, "JetBrainsMono Nerd Font Bold 9.5", 0.52, 0.52, 0.58, 0.95, 1);
		v2_draw_text(cr, mv[i], cx + m_w * 0.5, m_y + 50.0, "JetBrainsMono Nerd Font Bold 15", 0.95, 0.95, 0.98, 0.98, 1);
		di_draw_seg_hbar(cr, cx + 10.0, m_y + m_h - 20.0, m_w - 20.0, 6.0, 8,
			app->weather_loaded ? mf[i] : 0.15, 0.92, 0.92, 0.96);
	}

	/* 8-Hour OLED Forecast Strip */
	double sx = 22.0, sw = ((double)w - 44.0 - 7.0 * 8.0) / 8.0;
	double sy = 166.0, sh = fmax(100.0, (double)h - sy - 18.0);
	int tmin = 999, tmax = -999;
	for (int i = 0; i < 8; i++) {
		if (app->weather_hourly_t[i] < tmin) tmin = app->weather_hourly_t[i];
		if (app->weather_hourly_t[i] > tmax) tmax = app->weather_hourly_t[i];
	}
	if (tmax <= tmin) tmax = tmin + 1;
	for (int i = 0; i < 8; i++) {
		double bx = sx + i * (sw + 8.0);
		cairo_rounded_rect(cr, bx, sy, sw, sh, 14.0);
		cairo_set_source_rgba(cr, 0.105, 0.105, 0.120, 0.95);
		cairo_fill(cr);
		cairo_rounded_rect(cr, bx + 0.5, sy + 0.5, sw - 1.0, sh - 1.0, 14.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.055);
		cairo_set_line_width(cr, 1.0);
		cairo_stroke(cr);
		v2_draw_text(cr, app->weather_hourly_lbl[i][0] ? app->weather_hourly_lbl[i] : "--:00",
			bx + sw * 0.5, sy + 20.0, "JetBrainsMono Nerd Font 10", 0.54, 0.54, 0.60, 0.92, 1);
		snprintf(buf, sizeof(buf), "%d°", app->weather_loaded ? app->weather_hourly_t[i] : 0);
		v2_draw_text(cr, buf, bx + sw * 0.5, sy + 50.0, "JetBrainsMono Nerd Font Bold 14.5", 0.95, 0.95, 0.98, 0.98, 1);
		/* Mini relative temperature bar */
		double tf = app->weather_loaded ? clamp_d((double)(app->weather_hourly_t[i] - tmin) / (double)(tmax - tmin), 0.18, 1.0) : 0.35;
		double bh_max = fmax(16.0, sh - 80.0);
		double bh_cur = bh_max * tf;
		cairo_rounded_rect(cr, bx + sw * 0.5 - 3.0, sy + sh - 14.0 - bh_cur, 6.0, bh_cur, 3.0);
		cairo_set_source_rgba(cr, 0.92, 0.92, 0.96, 0.85);
		cairo_fill(cr);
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

static void on_hub_wifi_clicked(GtkButton *btn, gpointer data) {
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

static void on_hub_clock_chip_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (!app) return;
	int target = (app->hub_active_tab == 0) ? 1 : 0;
	if (target == 1 && !(app->media_available && app->media_track_str[0])) target = 0;
	hub_apply_view(app, target);
}

static void on_hub_time_chip_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (!app) return;
	if (app->hub_active_tab == 2) {
		int back = app->hub_prev_tab;
		if (back == 1 && !(app->media_available && app->media_track_str[0])) back = 0;
		if (back == 2) back = 0;
		hub_apply_view(app, back);
	} else {
		hub_apply_view(app, 2);
	}
}

static void on_hub_back_chip_clicked(GtkButton *btn, gpointer data) {
	(void)btn;
	struct bar_app *app = data;
	if (!app) return;
	int back = app->hub_prev_tab;
	if (back == 1 && !(app->media_available && app->media_track_str[0])) back = 0;
	if (back < 0 || back >= 2) back = 0;
	hub_apply_view(app, back);
}

static GtkWidget *make_ref_chip(struct bar_app *app, const char *glyph,
		const char *tooltip, GCallback cb) {
	GtkWidget *b = gtk_button_new_with_label(glyph);
	gtk_widget_add_css_class(b, "ref-chip");
	gtk_widget_set_focus_on_click(b, FALSE);
	gtk_widget_set_tooltip_text(b, tooltip);
	gtk_widget_set_size_request(b, 28, 24);
	gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
	g_signal_connect(b, "clicked", cb, app);
	return b;
}

static GtkWidget *build_single_hub_page(struct bar_app *app) {
	/* Chrome-free reference panel: the stack fills the whole 780x324 card and
	 * the only controls over it are the floating top-right chips. */
	GtkWidget *page = gtk_overlay_new();
	gtk_widget_set_hexpand(page, TRUE);
	gtk_widget_set_vexpand(page, TRUE);

	GtkWidget *tabs_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(tabs_row, "hub-tabs-bar");
	app->hub_inner_tabs_row = tabs_row;
	gtk_widget_set_visible(tabs_row, FALSE);

	GtkWidget *tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_set_homogeneous(GTK_BOX(tabs), TRUE);
	gtk_widget_set_hexpand(tabs, TRUE);
	const char *tlbls[5] = {
		TR("时钟", "Clock"),
		TR("媒体", "Media"),
		TR("时间", "Time"),
		TR("性能", "Performance"),
		TR("天气", "Weather"),
	};
	for (int i = 0; i < 5; i++) {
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
	gtk_stack_set_transition_duration(GTK_STACK(app->hub_stack), 300);
	gtk_widget_set_hexpand(app->hub_stack, TRUE);
	gtk_widget_set_vexpand(app->hub_stack, TRUE);

	/* Tab 0: OLED Pixel Clock + 3-Column BarMeters */
	app->hub_dash_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->hub_dash_area, TRUE);
	gtk_widget_set_vexpand(app->hub_dash_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->hub_dash_area), on_hub_dash_draw, app, NULL);
	GtkGesture *dash_drag = gtk_gesture_drag_new();
	g_signal_connect(dash_drag, "drag-begin", G_CALLBACK(on_di_meter_drag_begin), app);
	g_signal_connect(dash_drag, "drag-update", G_CALLBACK(on_di_meter_drag_update), app);
	g_signal_connect(dash_drag, "drag-end", G_CALLBACK(on_di_meter_drag_end), app);
	gtk_widget_add_controller(app->hub_dash_area, GTK_EVENT_CONTROLLER(dash_drag));
	gtk_stack_add_named(GTK_STACK(app->hub_stack), app->hub_dash_area, "dash");

	/* Tab 1: Media + Mirrored CAVA + 3-Column BarMeters */
	GtkWidget *med_ov = gtk_overlay_new();
	app->hub_media_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->hub_media_area, TRUE);
	gtk_widget_set_vexpand(app->hub_media_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->hub_media_area), on_hub_media_draw, app, NULL);
	GtkGesture *med_drag = gtk_gesture_drag_new();
	g_signal_connect(med_drag, "drag-begin", G_CALLBACK(on_di_meter_drag_begin), app);
	g_signal_connect(med_drag, "drag-update", G_CALLBACK(on_di_meter_drag_update), app);
	g_signal_connect(med_drag, "drag-end", G_CALLBACK(on_di_meter_drag_end), app);
	gtk_widget_add_controller(app->hub_media_area, GTK_EVENT_CONTROLLER(med_drag));
	gtk_overlay_set_child(GTK_OVERLAY(med_ov), app->hub_media_area);
	GtkWidget *m_ctrls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_add_css_class(m_ctrls, "ref-transport-row");
	gtk_widget_set_halign(m_ctrls, GTK_ALIGN_START);
	gtk_widget_set_valign(m_ctrls, GTK_ALIGN_END);
	gtk_widget_set_margin_start(m_ctrls, 280);
	gtk_widget_set_margin_bottom(m_ctrls, 46);
	GtkWidget *mp = gtk_button_new_with_label("󰒮");
	GtkWidget *mpp = gtk_button_new_with_label("󰐊");
	GtkWidget *mn = gtk_button_new_with_label("󰒭");
	app->hub_shuffle_btn = gtk_button_new_with_label("󰒞");
	app->hub_loop_btn = gtk_button_new_with_label("󰑖");
	app->hub_play_btn = mpp;
	gtk_widget_add_css_class(mp, "ref-transport-btn");
	gtk_widget_add_css_class(mpp, "ref-transport-btn");
	gtk_widget_add_css_class(mpp, "ref-transport-primary");
	gtk_widget_add_css_class(mn, "ref-transport-btn");
	gtk_widget_add_css_class(app->hub_shuffle_btn, "ref-transport-btn");
	gtk_widget_add_css_class(app->hub_loop_btn, "ref-transport-btn");
	gtk_widget_set_focus_on_click(mp, FALSE);
	gtk_widget_set_focus_on_click(mpp, FALSE);
	gtk_widget_set_focus_on_click(mn, FALSE);
	gtk_widget_set_focus_on_click(app->hub_shuffle_btn, FALSE);
	gtk_widget_set_focus_on_click(app->hub_loop_btn, FALSE);
	gtk_widget_set_tooltip_text(app->hub_shuffle_btn, TR("随机播放", "Shuffle"));
	gtk_widget_set_tooltip_text(app->hub_loop_btn, TR("循环播放", "Loop"));
	g_signal_connect(app->hub_shuffle_btn, "clicked", G_CALLBACK(on_shuffle_clicked), app);
	g_signal_connect(app->hub_loop_btn, "clicked", G_CALLBACK(on_loop_clicked), app);
	gtk_widget_set_size_request(mp, 34, 34);
	gtk_widget_set_size_request(mpp, 44, 36);
	gtk_widget_set_size_request(mn, 34, 34);
	gtk_widget_set_size_request(app->hub_shuffle_btn, 34, 34);
	gtk_widget_set_size_request(app->hub_loop_btn, 34, 34);
	g_signal_connect(mp, "clicked", G_CALLBACK(on_media_prev_clicked), app);
	g_signal_connect(mpp, "clicked", G_CALLBACK(on_media_playpause_clicked), app);
	g_signal_connect(mn, "clicked", G_CALLBACK(on_media_next_clicked), app);
	gtk_box_append(GTK_BOX(m_ctrls), app->hub_shuffle_btn);
	gtk_box_append(GTK_BOX(m_ctrls), mp);
	gtk_box_append(GTK_BOX(m_ctrls), mpp);
	gtk_box_append(GTK_BOX(m_ctrls), mn);
	gtk_box_append(GTK_BOX(m_ctrls), app->hub_loop_btn);
	app->hub_media_ctrls = m_ctrls;
	media_modes_sync_buttons(app);
	gtk_overlay_add_overlay(GTK_OVERLAY(med_ov), m_ctrls);
	lyrics_sync_button(app);
	hub_media_panel_sync(app);

	gtk_stack_add_named(GTK_STACK(app->hub_stack), med_ov, "media");

	/* Tab 2: Time Tools (Timer / Stopwatch / Focus / Alarm) */
	app->hub_time_area = gtk_drawing_area_new();
	gtk_widget_set_hexpand(app->hub_time_area, TRUE);
	gtk_widget_set_vexpand(app->hub_time_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->hub_time_area), on_hub_time_draw, app, NULL);
	GtkGesture *time_click = gtk_gesture_click_new();
	g_signal_connect(time_click, "pressed", G_CALLBACK(on_hub_time_clicked), app);
	gtk_widget_add_controller(app->hub_time_area, GTK_EVENT_CONTROLLER(time_click));
	gtk_stack_add_named(GTK_STACK(app->hub_stack), app->hub_time_area, "time");

	/* Tab 3: Performance */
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

	gtk_overlay_set_child(GTK_OVERLAY(page), app->hub_stack);

	/* Reference-style floating chips: no navigation bar, just compact
	 * top-right controls over the panel. */
	app->hub_chips = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_add_css_class(app->hub_chips, "ref-chips");
	gtk_widget_set_halign(app->hub_chips, GTK_ALIGN_END);
	gtk_widget_set_valign(app->hub_chips, GTK_ALIGN_START);
	gtk_widget_set_margin_top(app->hub_chips, 12);
	gtk_widget_set_margin_end(app->hub_chips, 20);

	app->hub_lyrics_btn = make_ref_chip(app, "󰨖", TR("歌词", "Lyrics"),
		G_CALLBACK(on_hub_lyrics_clicked));
	app->hub_clock_chip = make_ref_chip(app, "󰥔", TR("时钟 / 媒体", "Clock / Media"),
		G_CALLBACK(on_hub_clock_chip_clicked));
	app->hub_mixer_btn = make_ref_chip(app, "󰕾", TR("每应用音量", "App volume"),
		G_CALLBACK(on_hub_mixer_clicked));
	app->hub_queue_btn = make_ref_chip(app, "󰐑", TR("播放列表", "Playlist"),
		G_CALLBACK(on_hub_queue_clicked));
	app->hub_time_chip = make_ref_chip(app, "󱎫", TR("时间工具", "Time tools"),
		G_CALLBACK(on_hub_time_chip_clicked));
	GtkWidget *wifi_chip = make_ref_chip(app, "󰤨", "Wi-Fi",
		G_CALLBACK(on_hub_wifi_clicked));
	app->hub_wp_chip = make_ref_chip(app, "󰸉", TR("壁纸", "Wallpaper"),
		G_CALLBACK(on_hub_wallpaper_clicked));
	app->hub_pin_chip = make_ref_chip(app, "󰐃", TR("极简单时间胶囊", "Time-only pill"),
		G_CALLBACK(on_hub_pin_clicked));
	GtkWidget *set_chip = make_ref_chip(app, "󰒓", TR("设置", "Settings"),
		G_CALLBACK(on_hub_settings_clicked));
	GtkWidget *pwr_chip = make_ref_chip(app, "󰐥", TR("电源", "Power"),
		G_CALLBACK(on_hub_power_clicked));
	GtkWidget *close_chip = make_ref_chip(app, "󰅖", TR("收起", "Close"),
		G_CALLBACK(on_hub_close_clicked));
	gtk_widget_add_css_class(close_chip, "ref-chip-danger");

	gtk_box_append(GTK_BOX(app->hub_chips), app->hub_lyrics_btn);
	gtk_box_append(GTK_BOX(app->hub_chips), app->hub_clock_chip);
	gtk_box_append(GTK_BOX(app->hub_chips), app->hub_mixer_btn);
	gtk_box_append(GTK_BOX(app->hub_chips), app->hub_queue_btn);
	gtk_box_append(GTK_BOX(app->hub_chips), app->hub_time_chip);
	gtk_box_append(GTK_BOX(app->hub_chips), wifi_chip);
	gtk_box_append(GTK_BOX(app->hub_chips), app->hub_wp_chip);
	gtk_box_append(GTK_BOX(app->hub_chips), app->hub_pin_chip);
	gtk_box_append(GTK_BOX(app->hub_chips), set_chip);
	gtk_box_append(GTK_BOX(app->hub_chips), pwr_chip);
	gtk_box_append(GTK_BOX(app->hub_chips), close_chip);
	gtk_overlay_add_overlay(GTK_OVERLAY(page), app->hub_chips);

	app->hub_back_chip = make_ref_chip(app, "󰅁", TR("返回", "Back"),
		G_CALLBACK(on_hub_back_chip_clicked));
	gtk_widget_set_halign(app->hub_back_chip, GTK_ALIGN_START);
	gtk_widget_set_valign(app->hub_back_chip, GTK_ALIGN_CENTER);
	gtk_widget_set_margin_start(app->hub_back_chip, 10);
	gtk_widget_set_visible(app->hub_back_chip, FALSE);
	gtk_overlay_add_overlay(GTK_OVERLAY(page), app->hub_back_chip);

	(void)tabs_row;
	return page;
}

/* --- Feature 3: Refined Hand-Drawn Vector Radial Node Wi-Fi & Bluetooth Hub --- */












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

DEFINE_ORBIT_HANDLERS(clock, clk_orbit, app->clock_tank_area, false,
	(216.0 + ((double)w - 216.0 - 200.0) * 0.5), ((double)h * 0.5),
	(x >= 216.0 && x <= (double)w - 190.0))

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
	v2_draw_text(cr, mbuf, 16, 22, "Bricolage Grotesque Bold 13", fg[0], fg[1], fg[2], 1.0, 0);
	static const char *zh_dows[7] = {"一","二","三","四","五","六","日"};
	static const char *en_dows[7] = {"Mo","Tu","We","Th","Fr","Sa","Su"};
	const char *const *dows = is_zh_locale() ? zh_dows : en_dows;
	double cw = (cal_w - 24.0) / 7.0;
	for (int d = 0; d < 7; d++) {
		v2_draw_text(cr, dows[d], 12.0 + cw * (d + 0.5), 50, "Bricolage Grotesque 10", mut[0], mut[1], mut[2], 0.85, 1);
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
	v2_draw_text(cr, date_s, ccx, ccy + 28, "Bricolage Grotesque 11", mut[0], mut[1], mut[2], 0.9, 1);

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
	v2_draw_text(cr, app->weather_desc[0] ? app->weather_desc : "Clear", rx + 95, 102, "Bricolage Grotesque 12", mut[0], mut[1], mut[2], 0.92, 1);
	const char *ml[4] = { "WIND", "HUM", "RAIN", "FEEL" };
	double mf[4] = { clamp_d(app->weather_wind_kmh/40.0, 0, 1), app->weather_humid/100.0, app->weather_rain_pct/100.0, 0.55 };
	for (int i = 0; i < 4; i++) {
		double cx = rx + 24 + i * 47;
		v2_draw_ring(cr, cx, 184, 18, 3.0, app->weather_loaded ? mf[i] : 0.25, pri, mut);
		v2_draw_text(cr, ml[i], cx, 214, "Bricolage Grotesque 8", mut[0], mut[1], mut[2], 0.85, 1);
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
			"Bricolage Grotesque 9.5", mut[0], mut[1], mut[2], 0.9, 1);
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
		"Bricolage Grotesque Bold 13", m->on_surface[0], m->on_surface[1], m->on_surface[2], 1.0, 1);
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
		for (int i = 0; i < app->num_out_modes && app->disp_num_unique < 15; i++) {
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
	bool need_rebuild = (app->disp_built_src_count != app->num_out_modes);
	if (!need_rebuild && app->out_w > 0 && app->out_h > 0) {
		bool found = false;
		for (int i = 0; i < app->disp_num_unique; i++) {
			if (app->disp_mode_w[i] == app->out_w && app->disp_mode_h[i] == app->out_h) {
				found = true;
				break;
			}
		}
		if (!found) need_rebuild = true;
	}
	if (need_rebuild) {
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
		v2_draw_text(cr, dt, w * 0.5, h * 0.74, "Bricolage Grotesque 12", mut[0], mut[1], mut[2], 0.92, 1);
	} else if (dw->type == 1) {
		/* Media widget */
		v2_draw_cover_circle(cr, app, 40, h * 0.5, 30);
		v2_draw_text(cr, app->media_track_str[0] ? app->media_track_str : TR("暂无播放", "Nothing Playing"),
			82, h * 0.36, "Bricolage Grotesque Bold 13", fg[0], fg[1], fg[2], 1.0, 0);
		v2_draw_text(cr, app->media_artist_str[0] ? app->media_artist_str : "MPRIS",
			82, h * 0.66, "Bricolage Grotesque 11", mut[0], mut[1], mut[2], 0.9, 0);
	} else if (dw->type == 2) {
		/* Sysmon widget */
		v2_draw_ring(cr, 48, h * 0.5, 28, 5.0, app->cpu_pct / 100.0, pri, mut);
		char b[32];
		snprintf(b, sizeof(b), "%.0f%%", app->cpu_pct);
		v2_draw_text(cr, b, 48, h * 0.45, "JetBrainsMono Nerd Font Bold 12", fg[0], fg[1], fg[2], 1.0, 1);
		v2_draw_text(cr, "CPU", 48, h * 0.64, "Bricolage Grotesque 9", mut[0], mut[1], mut[2], 0.9, 1);
		v2_draw_ring(cr, w - 48, h * 0.5, 28, 5.0, app->ram_pct / 100.0, pri, mut);
		snprintf(b, sizeof(b), "%.0f%%", app->ram_pct);
		v2_draw_text(cr, b, w - 48, h * 0.45, "JetBrainsMono Nerd Font Bold 12", fg[0], fg[1], fg[2], 1.0, 1);
		v2_draw_text(cr, "RAM", w - 48, h * 0.64, "Bricolage Grotesque 9", mut[0], mut[1], mut[2], 0.9, 1);
	} else if (dw->type == 3) {
		/* Weather widget */
		char tb[24];
		if (app->weather_loaded) snprintf(tb, sizeof(tb), "%d°C", app->weather_temp_c);
		else snprintf(tb, sizeof(tb), "--°C");
		v2_draw_text(cr, "󰖙", 38, h * 0.5, "JetBrainsMono Nerd Font 26", pri[0], pri[1], pri[2], 0.95, 1);
		v2_draw_text(cr, tb, 76, h * 0.38, "JetBrainsMono Nerd Font Bold 24", fg[0], fg[1], fg[2], 1.0, 0);
		v2_draw_text(cr, app->weather_desc[0] ? app->weather_desc : TR("天气", "Weather"),
			76, h * 0.70, "Bricolage Grotesque 11.5", mut[0], mut[1], mut[2], 0.9, 0);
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
	GtkWidget *del_b = gtk_button_new_with_label("󰆴");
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



static void stg_open_section(struct bar_app *app, const char *key) {
	if (!app || !app->home_nav || !key) return;
	for (GtkWidget *c = gtk_widget_get_first_child(app->home_nav); c;
			c = gtk_widget_get_next_sibling(c)) {
		if (!GTK_IS_BUTTON(c)) continue;
		const char *p = g_object_get_data(G_OBJECT(c), "settings-page");
		if (p && strcmp(p, key) == 0) {
			g_signal_emit_by_name(c, "clicked");
			return;
		}
	}
}

static gboolean debug_wifi_pw_open_cb(gpointer data) {
	struct bar_app *app = data;
	if (app) show_wifi_pw_panel(app, "CoffeeShop");
	return G_SOURCE_REMOVE;
}

/* Development/visual-QA hook: KASUMI_DEBUG_PAGE=hub|clock|media|lyrics|time|
 * notify|notify_reply|device|call|wifi|bt|settings[...] opens that surface
 * shortly after startup, so screenshots don't need synthetic pointer input.
 * Harmless when unset. */
static gboolean debug_open_cb(gpointer data) {
	struct bar_app *app = data;
	const char *p = g_getenv("KASUMI_DEBUG_PAGE");
	if (!app || !p || !p[0]) return G_SOURCE_REMOVE;

	if (strcmp(p, "hub") == 0 || strcmp(p, "clock") == 0 ||
			strcmp(p, "media") == 0 || strcmp(p, "lyrics") == 0 ||
			strcmp(p, "time") == 0) {
		if (strcmp(p, "lyrics") == 0) {
			app->show_lyrics = true;
			lyrics_request(app);
		}
		show_island(app, ISLAND_SINGLE_HUB, app->notch_btn);
		int idx = 0;
		if (strcmp(p, "media") == 0 || strcmp(p, "lyrics") == 0) idx = 1;
		else if (strcmp(p, "time") == 0) idx = 2;
		hub_apply_view(app, idx);
	} else if (strcmp(p, "notify") == 0 || strcmp(p, "notify_reply") == 0) {
		const char *icon = "/home/archuser/.cache/sh70_ui/telegram_icon.png";
		if (access(icon, R_OK) != 0) icon = "telegram";
		GVariant *actions = NULL;
		GVariant *hints = NULL;
		if (strcmp(p, "notify_reply") == 0) {
			const char *acts[] = { "inline-reply", "Reply", "mark-read", "Mark read", NULL };
			actions = g_variant_new_strv(acts, -1);
			GVariantBuilder hb;
			g_variant_builder_init(&hb, G_VARIANT_TYPE("a{sv}"));
			g_variant_builder_add(&hb, "{sv}", "x-kde-reply-placeholder-text",
				g_variant_new_string("Reply to Ayşe…"));
			hints = g_variant_builder_end(&hb);
		}
		notifications_add(app, "Telegram", 0, icon, "Ayşe Demir",
			"Yarın buluşuyor muyuz?", actions, hints, 20000);
	} else if (strcmp(p, "device") == 0) {
		device_event_push(app, 1, true);
	} else if (strcmp(p, "call") == 0) {
		const char *acts[] = { "accept", "Kabul et", "decline", "Reddet", NULL };
		GVariant *actions = g_variant_new_strv(acts, -1);
		const char *icon = "/home/archuser/.cache/sh70_ui/telegram_icon.png";
		if (access(icon, R_OK) != 0) icon = "signal";
		notifications_add(app, "Signal", 0, icon, "Mehmet Kaya",
			"Gelen arama", actions, NULL, 30000);
	} else if (strcmp(p, "settings") == 0 || strcmp(p, "settings_clock") == 0 ||
			strcmp(p, "settings_media") == 0 || strcmp(p, "settings_panels") == 0 ||
			strcmp(p, "settings_display") == 0 || strcmp(p, "settings_about") == 0) {
		show_island(app, ISLAND_HOME, app->notch_btn);
		if (strcmp(p, "settings_media") == 0) stg_open_section(app, "media");
		else if (strcmp(p, "settings_panels") == 0) stg_open_section(app, "panels");
		else if (strcmp(p, "settings_display") == 0) stg_open_section(app, "display");
		else if (strcmp(p, "settings_about") == 0) stg_open_section(app, "about");
	} else if (strcmp(p, "wifi") == 0) {
		show_island(app, ISLAND_NETWORK, app->notch_btn);
	} else if (strcmp(p, "wifi_pw") == 0) {
		show_island(app, ISLAND_NETWORK, app->notch_btn);
		g_timeout_add(650, debug_wifi_pw_open_cb, app);
	} else if (strcmp(p, "bt") == 0) {
		show_island(app, ISLAND_BLUETOOTH, app->notch_btn);
	}
	return G_SOURCE_REMOVE;
}

static void on_activate(GtkApplication *gtk_app, gpointer user_data) {
	struct bar_app *app = user_data;
	app->gtk_app = gtk_app;

	GtkSettings *settings = gtk_settings_get_default();
	if (settings) {
		g_object_set(settings, "gtk-interface-color-scheme",
			GTK_INTERFACE_COLOR_SCHEME_DARK, NULL);
	}

	/* Monochrome shell: a neutral seed makes every Material colour token a
	 * pure grey, so no wallpaper/journal accent can leak into the island. */
	app->seed_r = 0.5;
	app->seed_g = 0.5;
	app->seed_b = 0.5;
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
	gtk_window_set_default_size(GTK_WINDOW(app->bar_win), 1260, 62);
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

	gtk_box_append(GTK_BOX(left_box), app->arch_btn);
	gtk_box_append(GTK_BOX(left_box), app->wp_btn);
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

	gtk_box_append(GTK_BOX(right_box), app->wifi_btn);
	gtk_box_append(GTK_BOX(right_box), app->vol_btn);
	gtk_box_append(GTK_BOX(right_box), app->bat_btn);
	gtk_box_append(GTK_BOX(right_box), app->draw_top_btn);
	gtk_box_append(GTK_BOX(right_box), app->ctrl_btn);
	gtk_box_append(GTK_BOX(right_box), app->power_btn);

	app->bar_left_box = left_box;
	app->bar_center_box = center_box;
	app->bar_right_box = right_box;

	/* Single Dynamic Island — Floating Capsule + Material You Hover Glow Marquee */
	app->cur_brt_pct = 85;
	app->cur_mic_pct = 75;
	app->di_meter_drag_idx = -1;
	app->di_timer_total_sec = 300.0;
	app->di_timer_rem_sec = 300.0;
	app->di_focus_total_sec = 1500.0;
	app->di_focus_rem_sec = 1500.0;
	app->di_alarm_hour = 8;
	app->di_alarm_min = 0;
	app->di_alarm_last_fired_min = -1;
	app->pill_cur_w = 340.0;
	app->pill_cur_h = 54.0;
	app->pill_hover_t = 1.0;
	app->bar_cur_h = 62;
	app->notch_wrap = gtk_overlay_new();
	gtk_widget_set_valign(app->notch_wrap, GTK_ALIGN_START);
	gtk_widget_set_visible(app->notch_wrap, FALSE);

	app->notch_btn = gtk_button_new();
	gtk_widget_add_css_class(app->notch_btn, "sb-notch-pill");
	gtk_widget_set_valign(app->notch_btn, GTK_ALIGN_START);
	app->notch_lbl = gtk_label_new("--:--");
	gtk_widget_set_visible(app->notch_lbl, FALSE);
	app->notch_pill_area = gtk_drawing_area_new();
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->notch_pill_area), 340);
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->notch_pill_area), 54);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->notch_pill_area), on_notch_pill_draw, app, NULL);
	gtk_widget_add_tick_callback(app->notch_pill_area, on_pill_anim_tick, app, NULL);
	gtk_button_set_child(GTK_BUTTON(app->notch_btn), app->notch_pill_area);
	g_signal_connect(app->notch_btn, "clicked", G_CALLBACK(on_notch_clicked), app);

	GtkEventController *nmot = gtk_event_controller_motion_new();
	g_signal_connect(nmot, "enter", G_CALLBACK(on_notch_enter), app);
	g_signal_connect(nmot, "leave", G_CALLBACK(on_notch_leave), app);
	g_signal_connect(nmot, "motion", G_CALLBACK(on_notch_pointer_motion), app);
	gtk_widget_add_controller(app->notch_btn, nmot);

	app->notch_glow_area = gtk_drawing_area_new();
	gtk_widget_set_can_target(app->notch_glow_area, FALSE);
	gtk_widget_set_hexpand(app->notch_glow_area, TRUE);
	gtk_widget_set_vexpand(app->notch_glow_area, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->notch_glow_area),
		on_notch_glow_draw, app, NULL);

	gtk_overlay_set_child(GTK_OVERLAY(app->notch_wrap), app->notch_btn);
	gtk_overlay_add_overlay(GTK_OVERLAY(app->notch_wrap), app->notch_glow_area);

	gtk_box_append(GTK_BOX(center_box), app->notch_wrap);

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
	gtk_stack_set_transition_duration(GTK_STACK(app->island_stack), 230);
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
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_notify_page(app), "notify");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_device_page(app), "device");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_call_page(app), "call");
	gtk_stack_add_named(GTK_STACK(app->island_stack), build_pill_preview_page(app), "pillpreview");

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
	const char *gtlbls[5] = {
		TR("时钟", "Clock"),
		TR("媒体", "Media"),
		TR("时间", "Time"),
		TR("性能", "Performance"),
		TR("天气", "Weather"),
	};
	for (int i = 0; i < 5; i++) {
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
	app->hub_g_pin_btn = gtk_button_new_with_label("󰐃");
	gtk_widget_add_css_class(app->hub_g_pin_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(app->hub_g_pin_btn, TR("固定灵动岛", "Pin Dynamic Island"));
	g_signal_connect(app->hub_g_pin_btn, "clicked", G_CALLBACK(on_hub_pin_clicked), app);

	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_set_btn);
	GtkWidget *g_close_btn = gtk_button_new_with_label("󰅖");
	gtk_widget_add_css_class(g_close_btn, "hub-tab-btn");
	gtk_widget_set_tooltip_text(g_close_btn, TR("收起灵动岛", "Close Dynamic Island"));
	g_signal_connect(g_close_btn, "clicked", G_CALLBACK(on_hub_close_clicked), app);

	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_pin_btn);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), app->hub_g_pwr_btn);
	gtk_box_append(GTK_BOX(app->hub_global_tabs), g_close_btn);
	gtk_widget_set_visible(app->hub_global_tabs, FALSE);

	gtk_widget_set_vexpand(app->island_stack, TRUE);
	/* Navigation bar (Wi-Fi/Bluetooth/Volume/Windows/Wallpaper/Settings/
	 * Power + hub tabs) is intentionally not attached while the island
	 * follows the reference's chrome-free panel. The widgets stay built so
	 * the feature can be brought back without rewriting them. */
	gtk_widget_set_visible(app->hub_global_tabs, FALSE);
	gtk_box_append(GTK_BOX(isl_shell), app->island_stack);

	app->island_card = tiny_morph_bin_new(isl_shell);
	gtk_widget_add_css_class(app->island_card, "di-card-shell");

	GtkEventController *card_motion = gtk_event_controller_motion_new();
	g_signal_connect(card_motion, "enter", G_CALLBACK(on_island_card_enter), app);
	g_signal_connect(card_motion, "leave", G_CALLBACK(on_island_card_leave), app);
	gtk_widget_add_controller(app->island_card, card_motion);
	GtkGesture *island_rc = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(island_rc), GDK_BUTTON_SECONDARY);
	g_signal_connect(island_rc, "pressed", G_CALLBACK(on_island_right_click), app);
	gtk_widget_add_controller(app->island_card, GTK_EVENT_CONTROLLER(island_rc));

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

	/* The old first-run hotkey sheet is opt-in now: it is a legacy overlay,
	 * not part of the reference island, and would cover the new UI at launch.
	 * Set KASUMI_SHOW_HOTKEYS=1 to bring it back. */
	if (g_getenv("KASUMI_SHOW_HOTKEYS")) {
		g_timeout_add(350, show_hotkeys_startup_cb, app);
	}

	usage_load(app);
	(void)build_widget_window;
	(void)on_open_widget_editor_clicked;

	connect_ipc(app);
	ipc_send(app, "GET_OUT\n");
	send_bar_inset_ipc(app, app->island_minimal_mode ? 34 : 62);
	apply_bar_style(app);
	poll_ext_telemetry(app);
	fetch_weather_async(app, false);
	update_network_fallback(app);
	on_status_tick(app);
	g_timeout_add_seconds(1, on_status_tick, app);
	notif_server_init(app);
	if (g_getenv("KASUMI_DEBUG_PAGE")) g_timeout_add(900, debug_open_cb, app);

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
		.ipc_fd = -1,
		.eq_fd = -1,
		.battery_pct = -1,
		.mixer_drag_row = -1,
		.media_shuffle = "Off",
		.media_loop = "None",
	};
	for (int i = 0; i < EQ_BARS; i++) {
		app.eq_bars[i] = 0.16;
		app.eq_target[i] = 0.16;
	}
	resolve_assets_dir(&app);
	/* Bundled reference typeface: registered as an app font so Pango/GTK use
	 * Bricolage Grotesque without installing it system-wide. */
	{
		FcInit();
		char font_path[1200];
		snprintf(font_path, sizeof(font_path), "%s/BricolageGrotesque.ttf", app.assets_dir);
		if (access(font_path, R_OK) == 0) {
			FcConfigAppFontAddFile(NULL, (const FcChar8 *)font_path);
		}
	}

	GtkApplication *gtk_app = gtk_application_new(
		"org.tinyniri.shell", G_APPLICATION_NON_UNIQUE);
	g_signal_connect(gtk_app, "activate", G_CALLBACK(on_activate), &app);
	g_signal_connect(gtk_app, "shutdown", G_CALLBACK(on_shutdown), &app);

	int status = g_application_run(G_APPLICATION(gtk_app), argc, argv);

	if (app.ipc_chan) g_io_channel_unref(app.ipc_chan);
	if (app.ipc_fd >= 0) close(app.ipc_fd);
	if (app.ipc_buf) g_string_free(app.ipc_buf, TRUE);
	if (app.pending_wins) g_ptr_array_free(app.pending_wins, TRUE);
	g_free(app.last_wins_sig);
	g_object_unref(gtk_app);
	return status;
}