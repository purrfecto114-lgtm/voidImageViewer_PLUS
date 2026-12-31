//
// Copyright 2025 voidtools / David Carpenter
// 
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//
// VoidImageViewer
// viv_state.h - the shared context layer (R70 split, transition state).
// Types, macros and extern declarations shared by the viv domain modules
// and the viv.c core. Definitions live in viv.c / the domain .c files.
// See docs/architecture/viv-split-spec.md 2.3 for the transition plan.
#ifndef VIV_STATE_H
#define VIV_STATE_H

#include "viv.h"

// ---- shared macros ----
#define _VIV_WM_REPLY							(WM_USER+1)
#define _VIV_WM_RETRY_RANDOM_EVERYTHING_SEARCH	(WM_USER+2)

#define _VIV_ZOOM_MAX 1024 // one ladder entry per 1% multiplicative zoom step. long enough that the 16x size cap is reachable even for photos much larger than the window.
#define _VIV_ZOOM_STEPS_PER_NOTCH 10 // zoom steps per wheel notch / zoom button click (~10.5%)
#define _VIV_ZOOM_SHRINK_STEPS 278 // the below-fit zoom-out range: 1.01^-278 is about one sixteenth of the best fit, mirroring the 16x native cap above it. the field report: pinch-out could never zoom below the best fit, so a fill-window upscale locked small images at a 200% minimum.

#define BCM_SETSHIELD	0x0000160C

#ifdef VERSION_X64
	#define VERSION_TARGET_MACHINE "(x64)"
#else
	#ifdef VERSION_ARM
		#define VERSION_TARGET_MACHINE "(ARM)"
	#else
		#ifdef VERSION_ARM64
			#define VERSION_TARGET_MACHINE "(ARM64)"
		#else
			#ifdef VERSION_X86
				#define VERSION_TARGET_MACHINE "(x86)"
			#else
				#error unknown target machine.
			#endif
		#endif
	#endif
#endif

#define _VIV_DEFAULT_SHUFFLE_ALLOCATED		(65536 / sizeof(_viv_playlist_t *))

#define _VIV_STRETCH_BLT_STITCH_SIZE		512

#ifndef WM_THEMECHANGED
#define WM_THEMECHANGED 0x031A
#endif

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

#ifndef TTM_SETTIPBKCOLOR
#define TTM_SETTIPBKCOLOR (WM_USER+19)
#endif

#ifndef TTM_SETTIPTEXTCOLOR
#define TTM_SETTIPTEXTCOLOR (WM_USER+20)
#endif

#ifndef TVM_SETBKCOLOR
#define TVM_SETBKCOLOR (TV_FIRST+29)
#endif

#ifndef TVM_SETTEXTCOLOR
#define TVM_SETTEXTCOLOR (TV_FIRST+30)
#endif

#define _VIV_HIDE_CURSOR_DELAY		2000
#define _VIV_RECENT_SAVE_DELAY		2000 // the deferred recent-files mru save: coalesces rapid opens so the ui thread never writes the ini mid-burst (the exit and endsession paths fold the pending write in).

#define _VIV_STATUS_PART_MAX 8

// R70: the five table counts are literals here, not sizeof measurements:
// msvc c resolves sizeof on an unsized extern to zero (warning c4034, and
// error c2229 when the zero sizes a struct member), so a header macro can
// never measure a table defined in another translation unit. each defining
// unit pins its literal to the real table with a c_assert - a table edit
// that forgets the count fails the build.
#define _VIV_ANIMATION_RATE_MAX	21
#define _VIV_ANIMATION_RATE_ONE	10

#define _VIV_SLIDESHOW_RATE_PRESET_COUNT	15

#define _VIV_OPTIONS_PAGE_COUNT	3

#define _VIV_COMMAND_COUNT	164

#define _VIV_ASSOCIATION_COUNT	19

#define _VIV_SUPPORTED_EXTENSION_COUNT	19

#define _VIV_DIALOG_FONT_PROP L"VIV_DFONT"

#define _VIV_DARK_OWNERDRAW_PROP L"VIV_DARK_OD"

#define _VIV_DARK_BUTTON_THEME_PROP L"VIV_DARK_BT"

// ---- shared types ----
enum
{
	_VIV_COPYDATA_COMMAND_LINE,
	_VIV_COPYDATA_OPEN_EVERYTHING_SEARCH,
	_VIV_COPYDATA_ADD_EVERYTHING_SEARCH,
	_VIV_COPYDATA_RANDOM_EVERYTHING_SEARCH,
};

enum
{
	_VIV_DOING_NOTHING,
	_VIV_DOING_SCROLL,
	_VIV_DOING_MSCROLL,
	_VIV_DOING_1TO1SCROLL,
};

enum
{
	_VIV_REPLY_LOAD_IMAGE_COMPLETE = 0,
	_VIV_REPLY_LOAD_IMAGE_FAILED,
	_VIV_REPLY_LOAD_IMAGE_FIRST_FRAME,
	_VIV_REPLY_LOAD_IMAGE_ADDITIONAL_FRAME,
};

enum
{
	_VIV_MENU_ROOT=0,
	_VIV_MENU_FILE,
	_VIV_MENU_EDIT,
	_VIV_MENU_VIEW,
	_VIV_MENU_VIEW_PRESET,
	_VIV_MENU_VIEW_WINDOW_SIZE,
	_VIV_MENU_VIEW_LAYOUT,
	_VIV_MENU_VIEW_ZOOM,
	_VIV_MENU_VIEW_ONTOP,
	_VIV_MENU_VIEW_BACKDROP,
	_VIV_MENU_VIEW_RENDERER,
	_VIV_MENU_SLIDESHOW,
	_VIV_MENU_SLIDESHOW_RATE,
	_VIV_MENU_ANIMATION,
	_VIV_MENU_NAVIGATE,
	_VIV_MENU_NAVIGATE_SORT,
	_VIV_MENU_NAVIGATE_PLAYLIST,
	_VIV_MENU_HELP,
	_VIV_MENU_FILE_RECENT,
	_VIV_MENU_COUNT,
};

// a reply from the image load thread
typedef struct _viv_reply_s
{
	struct _viv_reply_s *next;
	DWORD type;
	DWORD size;
	// data follows
	
}_viv_reply_t;

// a mipmap level
typedef struct _viv_mip_s
{
	HBITMAP hbitmap;
	struct _viv_mip_s *mipmap;
	
}_viv_mipmap_t;

// a frame in the image.
// there might be more than one.
typedef struct _viv_frame_s
{
	HBITMAP hbitmap;
	
	// next mipmap level.
	// NULL if not computed.
	_viv_mipmap_t *mipmap;
	
	// frame delay in milliseconds.
	DWORD delay;
	
}_viv_frame_t;

// one held image: the file identity, the decoded frames and the
// frame-set's dimensions. the current image, the last-image cache and
// the preload slot are three instances of this one type - what the
// physical split era carried as three parallel families of loose
// globals (every move between them a hand-written field list, every
// gate naming each family's variables one by one) is one type with
// one set of lifecycle primitives. see _viv_slot_take and
// _viv_slot_clear_frames in viv_load.c: the take moves a whole slot
// in one call, so the next field added to a held image can no longer
// be forgotten in one of the hand-written moves.
typedef struct _viv_image_slot_s
{
	// the file this slot holds. cFileName[0] == 0: no file.
	WIN32_FIND_DATA fd;

	// the decoded frames. NULL when the slot is empty.
	_viv_frame_t *frames;

	// declared frame count, 1 for a static image, > 1 for an animation.
	int frame_count;

	// frames decoded so far; equals frame_count when the set is complete.
	// the last cache only ever fills complete sets, so its two counts
	// always agree; the preload slot and the current image can hold a
	// partial animation while the decode is still arriving.
	int frame_loaded_count;

	// the frame-set width in pixels.
	int image_wide;

	// the frame-set height in pixels.
	int image_high;

	// the preload role's dispatch lifecycle: 0 filling, 1 complete,
	// 2 failed. this is role metadata, not slot content - the current
	// and last roles leave it zero, and _viv_slot_take never moves it.
	BYTE state;

	// 1 = the frames baked the backdrop under transparent pixels at
	// decode (alpha imagery). a backdrop change must reload these;
	// opaque imagery wears the mat at paint and a reload buys
	// nothing (the field report's lag family).
	int alpha_baked;
}_viv_image_slot_t;

typedef struct _viv_reply_load_image_first_frame_s
{
	UINT wide;
	UINT high;
	UINT frame_count;
	_viv_frame_t frame;
	BYTE is_low_res; // 1 = progressive preview frame (embedded thumbnail), the full frame follows
	BYTE alpha_baked; // 1 = the decode baked the backdrop under transparent pixels (a backdrop change must reload these)
	
}_viv_reply_load_image_first_frame_t;

typedef struct _viv_playlist_s
{
	struct _viv_playlist_s *next;
	struct _viv_playlist_s *prev;
	WIN32_FIND_DATA fd;
	
}_viv_playlist_t;

typedef struct _viv_command_s
{
	localization_id_t localization_id;
	WORD flags;
	BYTE menu_id;
	WORD command_id;
}_viv_command_t;

// the command table extern: the key-list type and every domain that walks
// the menus index the table, so the extern prints with the type it serves.
extern _viv_command_t _viv_commands[];

typedef struct _viv_nav_item_s
{
	WIN32_FIND_DATA fd;
	struct _viv_nav_item_s *next;
	
}_viv_nav_item_t;

typedef struct _viv_webp_s
{
	DWORD wide;
	DWORD high;
	HDC screen_hdc;
	HDC mem_hdc;
	int has_alpha;
	int frame_index;
	DWORD frame_count;
	DWORD last_delay;
	int orientation;
	
}_viv_webp_t;

typedef struct _viv_name_mapping_s
{
	UINT count;
	SHNAMEMAPPING *mappings;
}_viv_name_mapping_t;

typedef struct _viv_key_list_s
{
	config_key_t *start[_VIV_COMMAND_COUNT];
	config_key_t *last[_VIV_COMMAND_COUNT];
	
}_viv_key_list_t;

// ---- core (viv.c) functions exported to the domains ----
void _viv_exit(void);
void _viv_kill(void);
int __cdecl main(int argc,char **argv);
int _viv_icompare_w(const wchar_t *a,const wchar_t *b);
CLIPFORMAT _viv_get_CF_PREFERREDDROPEFFECT(void);
// the R76 wndproc domain split: the WM_COPYDATA handler forwards the
// command line here, the core init consumes it.
void _viv_process_command_line(wchar_t *cl);

// ---- shared state (definitions remain in viv.c) ----
extern HMODULE _viv_stobject_hmodule;
extern _viv_playlist_t *_viv_playlist_start;
extern int _viv_playlist_count;
extern _viv_playlist_t **_viv_playlist_shuffle_indexes;
extern int _viv_playlist_shuffle_allocated;
extern HWND _viv_hwnd;
extern HWND _viv_status_hwnd;
extern float _viv_animation_rates[];
extern int _viv_animation_rate_pos;
extern BYTE _viv_animation_play;
extern BYTE _viv_1to1;
extern BYTE _viv_have_old_zoom;
extern WIN32_FIND_DATA *_viv_current_fd;
extern int _viv_view_x;
extern int _viv_view_y;
extern double _viv_view_ix;
extern double _viv_view_iy;
extern int _viv_zoom_pos;
extern float _viv_zoom_scales[_VIV_ZOOM_MAX];
extern BYTE _viv_image_is_low_res;
// the image slots: the image on screen, the cache ring and the
// background preload slot. the ring replaced the single last-image
// cache - seat [0] is the newest (the LRU head), the entries live
// dense at the head, and config_cache_count sizes the active run
// (the settings page clears the ring when the count changes). the
// definitions live in viv.c; every lifecycle move between the slots
// lives in viv_load.c behind the slot primitives, and the cache-set
// ceiling prices the current slot, every ring seat and the preload
// through the one _viv_slot_bytes helper.
#define VIV_CACHE_SLOTS	8
extern _viv_image_slot_t _viv_slot_current;
extern _viv_image_slot_t _viv_slot_cache[VIV_CACHE_SLOTS];
extern _viv_image_slot_t _viv_slot_preload;
// the preload chain: how many images the current settle point has
// already preloaded into the ring. the settle and the two navigation
// hit paths reset it; a finished preload increments it, promotes into
// the ring and walks on while more images are asked for.
extern int _viv_preload_chain_count;
extern int _viv_frame_position;
extern BYTE _viv_frame_looped;
extern BYTE _viv_is_slideshow_timeup;
extern VIV_UINT64 _viv_timer_tick;
extern BYTE _viv_is_animation_timer;
extern VIV_UINT64 _viv_animation_timer_tick_start;
extern BYTE _viv_doing;
extern int _viv_doing_x;
extern int _viv_doing_y;
extern BYTE _viv_fullscreen_is_maxed;
extern BYTE _viv_is_fullscreen;
extern BYTE _viv_is_slideshow;
extern BYTE _viv_is_hide_cursor_timer;
extern int _viv_mousemove_x;
extern int _viv_mousemove_y;
extern BYTE _viv_in_popup_menu;
extern HMENU _viv_hmenu;
extern int _viv_dst_pos_x;
extern int _viv_dst_pos_y;
extern CRITICAL_SECTION _viv_cs;
extern HANDLE _viv_load_image_thread;
extern BYTE _viv_load_is_preload;
extern wchar_t *_viv_load_image_filename;
extern WIN32_FIND_DATA *_viv_load_image_next_fd;
extern BYTE _viv_load_image_next_is_preload;
extern volatile LONG _viv_load_image_terminate;
// the cooperative cancel flag's read side: one writer (the ui thread)
// and readers on both threads. the interlocked forms carry the barrier
// the plain volatile read does not on the arm legs - msvc defaults to
// /volatile:iso on arm (no acquire, no release) and the zig clang legs
// never had them. the compare-exchange swaps 0 for 0: it changes
// nothing, it only reads with a full fence.
#define _VIV_LOAD_TERMINATED() (InterlockedCompareExchange(&_viv_load_image_terminate,0,0) != 0)
// the loader's stage marker ("open" / "decode" / "frames" / "webp" /
// "qoi" / "wic" / "done"): written only by the loader thread, read by the
// exit timeout so a hard kill can at least report where the thread spent
// its last seconds. a stale value only names the previous stage. the
// pointer rides interlocked forms both sides (plain volatile carries no
// barrier - the same rule the terminate flag took in the fifth audit).
extern PVOID volatile _viv_load_stage;
// set by the budget refusals (canvas / working set / animation) and read
// by the status line: the user sees why a file was refused, not just that
// it failed. cleared when the next load dispatches. the loader thread
// raises these and the ui thread reads and clears them, so they ride the
// same interlocked forms as the cancel flag: plain volatile carries no
// barrier on the arm legs, the writes answer interlockedexchange and the
// reads answer the 0-for-0 compare-exchange (the refusal's value is a
// flag, never a counter - the exchanged constants are only 0 and 1).
extern volatile LONG _viv_load_refused_budget;
extern volatile LONG _viv_load_refused_input_size;
#define _VIV_LOAD_REFUSED_READ(flag) (InterlockedCompareExchange(&(flag),0,0) != 0)
#define _VIV_LOAD_REFUSED_SET(flag) InterlockedExchange(&(flag),1)
#define _VIV_LOAD_REFUSED_CLEAR(flag) InterlockedExchange(&(flag),0)
// set when a hardware renderer the user picked refuses the current
// image and the gdi path paints it - read by the status line so the
// fallback names itself. cleared when the next load dispatches.
extern BYTE _viv_hw_render_fallback;
extern _viv_reply_t *_viv_reply_start;
extern _viv_reply_t *_viv_reply_last;
// the reply queue's wakeup duty flag (see _viv_reply_add / _viv_on__reply):
// exactly one enqueue per drain cycle owns the postmessage; a refused
// post hands the duty back so the next enqueue posts again.
extern int _viv_reply_posted;
extern wchar_t *_viv_status_temp_text;
extern HFONT _viv_about_hfont;
extern wchar_t *_viv_last_open_file;
extern wchar_t *_viv_last_open_folder;
extern _viv_nav_item_t **_viv_nav_items;
extern _viv_nav_item_t *__viv_nav_item_start;
extern int _viv_nav_item_count;
extern int _viv_nav_folder_neighbor;
extern wchar_t *_viv_random;
extern DWORD _viv_random_tot_results;
extern volatile LONG _viv_is_animation_timer_event;
extern BYTE _viv_last_is_prev;
extern BYTE _viv_should_activate_preload_on_load;
extern int _viv_load_render_wide;
extern int _viv_load_render_high;
extern WIN32_FIND_DATA *_viv_load_fd;
extern BYTE _viv_load_image_allow_draw;
extern BYTE _viv_file_not_found;
extern BYTE _viv_load_failed;
extern BYTE _viv_is_tracking_mouse;
extern BYTE _viv_is_mouseover;
extern BYTE _viv_prevent_on_deactivate;
extern int _viv_load_frame_count;
extern int _viv_src_pixel_x;
extern int _viv_src_pixel_y;
extern BYTE _viv_src_pixel_r;
extern BYTE _viv_src_pixel_g;
extern BYTE _viv_src_pixel_b;
// the R70 missing-export fixups: three core states the domain modules read
// or write directly (the one-shot split left them static in the core; CI
// caught the undeclared identifiers in chrome and dialogs).
extern wchar_t _viv_status_part_text[_VIV_STATUS_PART_MAX][STRING_SIZE];
extern BYTE _viv_is_cursor_shown;

extern _viv_key_list_t *_viv_key_list;
extern const char *_viv_association_extensions[];
extern const char *_viv_supported_extensions[];
extern const localization_id_t _viv_association_description_localization_id_array[];
extern const char *_viv_association_icon_locations[];
extern int _viv_recent_save_dirty;
extern HDC _viv_paint_hdc;
// created lazily in the wndproc WM_PAINT handler, released in _viv_kill.
extern HBRUSH _viv_background_hbrush;
extern COLORREF _viv_background_hbrush_color;
extern HBRUSH _viv_dialog_dark_hbrush;
extern HBRUSH _viv_dark_chrome_hbrushes[4];
extern HBRUSH _viv_about_light_hbrushes[2];
extern HBRUSH _viv_backdrop_solid_hbrush;
extern COLORREF _viv_backdrop_solid_color;
extern HBRUSH _viv_backdrop_checker_hbrush;
extern HBITMAP _viv_backdrop_checker_hbitmap;
extern int _viv_backdrop_checker_cell;

#endif
