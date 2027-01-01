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
// viv_chrome.c - window dressing: rebar, toolbar, status bar, fullscreen, cursors.
// the menu bar strip is owned by viv_menubar.c (the remade top bar).
// Pure physical move from viv.c (R70 split): bodies are unchanged.
#include "viv.h"
#include "viv_state.h"
#include "viv_toolbar.h"
#include "viv_chrome.h"
#include "viv_dark.h"
#include "viv_menubar.h"
#include "viv_queue.h"
#include "viv_render.h"
#include "viv_view.h"
#include "viv_rotation.h"
#include "viv_dialogs.h"

// forward declarations (order preserved from viv.c)
static LRESULT (CALLBACK *_viv_old_status_proc)(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam) = NULL; // old status bar proc

void _viv_update_title(void);
void _viv_on_size(void);
HBRUSH _viv_dark_chrome_brush(int which);
int _viv_paint_begin(HDC hdc,int wide,int high);
void _viv_paint_kill(void);
void _viv_toggle_fullscreen(void);
HFONT _viv_menu_font(void);
void _viv_menu_font_drop(void);
static HWND _viv_pixel_chip_hwnd;
static BYTE _viv_pixel_chip_tracking;
static void _viv_status_tooltip_apply_colors(void);
// the status bar's xx/xx pane index: set by the layout walk, read by the
// badge click long before the pane globals' home further down the file.
static int _viv_status_index_pane;
void _viv_apply_dark_mode(int repaint);
int _viv_is_window_maximized(HWND hwnd);
void _viv_update_ontop(void);
void _viv_update_prevent_sleep(void);
void _viv_status_show(int show);
void _viv_controls_show(int show);
void _viv_status_update(void);
static void _viv_status_set(int part,const wchar_t *text);
static HWND _viv_status_tooltip_hwnd;
static wchar_t _viv_status_info_tip[STRING_SIZE];

enum
{
	_VIV_STATUS_INFO_TOOL,
	_VIV_STATUS_LINK_TOOL,
	_VIV_STATUS_TOOL_COUNT
};
int _viv_status_draw_item(DRAWITEMSTRUCT *draw_item);
int _viv_get_status_high(void);
int _viv_get_controls_high(void);
static LRESULT CALLBACK _viv_status_proc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)

{
	static int pressed_command;
	static wchar_t pressed_file[STRING_SIZE];

	switch (msg) 

	{	

		case WM_ERASEBKGND:

		{

			RECT rect;

				// the comctl status class paints its own face from the light

				// palette even under the dark theme class (the field report: the

				// flat light slab under the dark canvas). the strip erases with

				// the chrome token - the same face the menu bar, the toolbar

				// and the owner drawn panes ride, in both themes.

				GetClientRect(hwnd,&rect);

				FillRect((HDC)wParam,&rect,viv_theme_brush(VIV_TK_CHROME));

				return 1;

		}

		case WM_PAINT:

		{

			LRESULT result;

			// the control paints the panes, the sunken top edge and the

			// size grip. in the dark ui the edge and the grip are the two

			// bits left light: repaint them with the chrome palette after

			// the native pass, so the bottom band reads as one dark chrome.

			result = CallWindowProc(_viv_old_status_proc,hwnd,msg,wParam,lParam);

			if (_viv_status_hwnd)

			{

				RECT client_rect;

				RECT rect;

				HDC hdc;

				int wide;

				hdc = GetDC(hwnd);

				if (hdc)

				{

					GetClientRect(hwnd,&client_rect);

					wide = client_rect.right - client_rect.left;

					// one physical-pixel hairline; erase the native highlight

					// below it with the strip face in both themes.

					rect.left = 0;

					rect.top = 0;

					rect.right = wide;

					rect.bottom = 1;

					FillRect(hdc,&rect,_viv_dark_chrome_brush(1));

					rect.top = 1;

					rect.bottom = 2;

					FillRect(hdc,&rect,viv_theme_brush(VIV_TK_CHROME));

					// the size grip: the native one paints light dots. repaint

					// the box with the dark face and dot it ourselves, only when

					// a grip is actually served: the native one under a thick

					// frame, or our own corner answer in the borderless layout

					// (the wm_nchittest handoff above - the control suppresses

					// its own grip there, so the dark repaint draws ours).

					if ((((GetWindowLong(_viv_hwnd,GWL_STYLE)) & WS_THICKFRAME) || (!config_show_thickframe)) && (!IsZoomed(_viv_hwnd)) && (!_viv_is_fullscreen))

					{

						RECT grip_rect;

						int grip_wide;

						int grip_high;

						int step;

						int dot_x;

						int dot_y;

						grip_wide = os_GetSystemMetricsForDpi(SM_CXVSCROLL,os_logical_wide);

						grip_high = os_GetSystemMetricsForDpi(SM_CYVSCROLL,os_logical_high);

						if ((grip_wide > 0) && (grip_high > 0) && (grip_wide < wide) && (grip_high < (client_rect.bottom - client_rect.top)))

						{

							grip_rect.left = client_rect.right - grip_wide;

							grip_rect.top = client_rect.bottom - grip_high;

							grip_rect.right = client_rect.right;

							grip_rect.bottom = client_rect.bottom;

							FillRect(hdc,&grip_rect,viv_theme_brush(VIV_TK_CHROME));

							step = (grip_wide < grip_high) ? (grip_wide / 6) : (grip_high / 6);

							if (step < 2)

							{

								step = 2;

							}

							// the classic triangle of dots anchored at the corner.

							for(dot_x=0;dot_x<3;dot_x++)

							{

								for(dot_y=0;dot_y<(3 - dot_x);dot_y++)

								{

									SetPixel(hdc,grip_rect.right - 2 - (dot_x * step),grip_rect.bottom - 2 - (dot_y * step),viv_theme_color(VIV_TK_TEXT2));

								}

							}

						}

					}

					ReleaseDC(hwnd,hdc);

				}

			}

			return result;

		}

		case WM_DRAWITEM:

			// the owner drawn panes (defensive route: see _viv_status_draw_item).

			if (_viv_status_draw_item((DRAWITEMSTRUCT *)lParam))

			{

				return 1;

			}

			break;

		case WM_CTLCOLOREDIT:

			// the zoom pane's in place editor: the strip palette owns the
			// colors so the field reads as part of the chrome, not a foreign
			// control - the chrome token and text token, the same pair the
			// pane paint rides. (the selection highlight stays the system
			// color - the edit control offers no custom one; it lives only
			// while the editor is open.)
			SetBkColor((HDC)wParam,viv_theme_color(VIV_TK_CHROME));
			SetTextColor((HDC)wParam,viv_theme_color(VIV_TK_TEXT));
			
			return (LRESULT)viv_theme_brush(VIV_TK_CHROME);
			
		case WM_NOTIFY:
		{
			NMTTDISPINFOW *tip = (NMTTDISPINFOW *)lParam;
			if (tip && tip->hdr.hwndFrom == _viv_status_tooltip_hwnd && tip->hdr.code == TTN_GETDISPINFOW)
			{
				tip->lpszText = tip->hdr.idFrom == _VIV_STATUS_INFO_TOOL ? _viv_status_info_tip : _viv_slot_current.fd.cFileName;
				tip->hinst = NULL;
				return 0;
			}
			break;
		}

		case WM_SETCURSOR:
			if (LOWORD(lParam) == HTCLIENT)
			{
				POINT point;
				if (GetCursorPos(&point) && ScreenToClient(hwnd,&point) && _viv_status_file_command_at(point))
				{
					SetCursor(LoadCursor(NULL,IDC_HAND));
					return TRUE;
				}
			}
			break;

		case WM_LBUTTONDOWN:
		{
			POINT point = {GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam)};
			pressed_command = _viv_status_file_command_at(point);
			if (pressed_command)
			{
				string_copy(pressed_file,_viv_slot_current.fd.cFileName);
				if (_viv_status_tooltip_hwnd) SendMessage(_viv_status_tooltip_hwnd,TTM_POP,0,0);
				SetCapture(hwnd);
				return 0;
			}
			break;
		}

		case WM_LBUTTONUP:
			if (pressed_command)
			{
				POINT point = {GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam)};
				int command = pressed_command;
				pressed_command = 0;
				ReleaseCapture();
				if (string_compare(pressed_file,_viv_slot_current.fd.cFileName) == 0 &&
					_viv_status_file_command_at(point) == command)
				{
					if (command == VIV_ID_VIEW_QUEUE && _viv_status_index_pane >= 0)
					{
						RECT idx_rc;
						if (SendMessage(_viv_status_hwnd,SB_GETRECT,_viv_status_index_pane,(LPARAM)&idx_rc))
							_viv_queue_toggle_at(_viv_status_hwnd,&idx_rc);
						else
							_viv_queue_toggle();
					}
					else
						SendMessage(_viv_hwnd,WM_COMMAND,MAKEWPARAM(command,0),0);
				}
				return 0;
			}
			break;

		case WM_CAPTURECHANGED:
			pressed_command = 0;
			break;

		case WM_NCHITTEST:
		{
			LRESULT result;
			
			result = CallWindowProc(_viv_old_status_proc,hwnd,msg,wParam,lParam);
			
			// the native grip is suppressed when the parent carries no thick
			// frame (the control paints nothing and answers nothing there),
			// so the borderless layout lost the corner entirely: the strip
			// covers the bottom of the client area and the parent's own thin
			// edge band never sees a hit test. answer the grip box for the
			// manual resize instead - the corner is a corner again, mouse
			// and touch alike (the same box the dark repaint draws).
			if ((result == HTCLIENT) && (!config_show_thickframe) && (!_viv_is_fullscreen) && (!IsZoomed(_viv_hwnd)))
			{
				POINT pt;
				RECT rect;
				int grip_wide;
				int grip_high;
				
				pt.x = GET_X_LPARAM(lParam);
				pt.y = GET_Y_LPARAM(lParam);
				
				ScreenToClient(hwnd,&pt);
				
				GetClientRect(hwnd,&rect);
				
				grip_wide = os_GetSystemMetricsForDpi(SM_CXVSCROLL,os_logical_wide);
				grip_high = os_GetSystemMetricsForDpi(SM_CYVSCROLL,os_logical_high);
				
				if ((grip_wide > 0) && (grip_high > 0) && (grip_wide < rect.right - rect.left) && (grip_high < rect.bottom - rect.top) && (pt.x >= rect.right - grip_wide) && (pt.y >= rect.bottom - grip_high))
				{
					return HTBOTTOMRIGHT;
				}
			}
			
			return result;
		}
		
		case WM_NCLBUTTONDOWN:
			// the corner answer above arrives here: hand the size loop to
			// the parent, the same post the parent's own manual-band resize
			// sends (the comctl grip does the same forward under a thick
			// frame).
			if ((wParam == HTBOTTOMRIGHT) && (!config_show_thickframe) && (!_viv_is_fullscreen))
		{
				PostMessage(GetParent(hwnd),WM_SYSCOMMAND,(SC_SIZE | WMSZ_BOTTOMRIGHT),lParam);
				
				return 0;
		}
			
			break;

	}

	return CallWindowProc(_viv_old_status_proc,hwnd,msg,wParam,lParam);

}

static LRESULT CALLBACK _viv_fullscreen_proc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam);
void _viv_status_set_temp_text(wchar_t *text);
void _viv_status_update_temp_pos_zoom(void);
void _viv_status_update_slideshow_rate(void);
void _viv_zoomui_update(void);
void _viv_show_cursor(void);
void _viv_hide_cursor(void);
int _viv_should_show_cursor(void);
void _viv_update_show_cursor(void);
void _viv_start_hide_cursor_timer(void);

static RECT _viv_fullscreen_rect;
static int _viv_fullscreen_zoom_offset = 0;
static BYTE _viv_prevent_on_size = 0; // don't process WM_SIZE changes.
static BYTE _viv_is_prevent_sleep = 0;
// rc.17: the failure line the status panes show - not found, the load
// failure and its two budget refusals - lifted out of the status
// assembly so the title bar can borrow it: the minimal and compact
// presets hide the status bar, and a load that fails there had no
// face anywhere (the review's "the failure is all black"). returns 0
// when nothing failed.
// 1.1.16: the faceless three (minimal, compact, fullscreen) strip the
// caption too, so the borrow rides the window text into the dark -
// the paint path asks the same line now and draws it in the view,
// the one strip every preset keeps (the export is that ask).
const wchar_t *_viv_status_failure_line(wchar_t *buf)
{
	if (_viv_file_not_found)
	{
		string_copy_utf8_string(buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_FILE_NOT_FOUND));
		
		return buf;
	}
	
	if (_viv_load_failed)
	{
		// the budget refusals carry their own line.
		if (_VIV_LOAD_REFUSED_READ(_viv_load_refused_input_size))
		{
			string_copy_utf8_string(buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_INPUT_OVER_LIMIT));
		}
		else
		if (_VIV_LOAD_REFUSED_READ(_viv_load_refused_budget))
		{
			string_copy_utf8_string(buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_IMAGE_OVER_BUDGET));
		}
		else
		{
			string_copy_utf8_string(buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_FAILED_TO_LOAD_IMAGE));
		}
		
		return buf;
	}
	
	return 0;
}

// the failure's last-resort face: the presets that hide the status
// bar leave the title borrow as the only strip that can say why
// the screen is empty - and the presets that also strip the caption
// (minimal, compact, fullscreen) leave even that dark. the view
// itself carries the line then: every preset keeps a client area,
// the same state the panes and the title read answers here, and the
// next successful load's own repaint covers it (the background fill
// runs on every paint - the invalidate that moves the face onto the
// screen rides the title borrow it mirrors).
void _viv_paint_failure_face(HDC hdc,int view_top,int wide,int high)
{
	wchar_t failure_buf[STRING_SIZE];
	HFONT face_font;
	HGDIOBJ last_face_font;
	RECT face_rect;

	if (!_viv_status_failure_line(failure_buf))
	{
		return;
	}

	face_font = _viv_menu_font();
	last_face_font = 0;

	if (face_font)
	{
		last_face_font = SelectObject(hdc,face_font);
	}

	SetBkMode(hdc,TRANSPARENT);
	SetTextColor(hdc,viv_theme_color(VIV_TK_TEXT));

	face_rect.left = 0;
	face_rect.top = view_top;
	face_rect.right = wide;
	face_rect.bottom = view_top + high;

	DrawTextW(hdc,failure_buf,-1,&face_rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);

	if (last_face_font)
	{
		SelectObject(hdc,last_face_font);
	}
}
void _viv_update_title(void)
{
	wchar_t window_title[STRING_SIZE+STRING_SIZE];
	const wchar_t *filename;
	// the failure line's storage lives at function scope: the
	// borrow below must survive the block that fills it (the old
	// in-block buffer was read one deref past its closing brace).
	wchar_t failure_buf[STRING_SIZE];

	window_title[0] = 0;
	filename = L"";

	// the title answers the image on screen (the status bar already
	// does): during a first load the request fd names a file nothing
	// shows yet - the title would name a file the window never
	// painted.
	switch(config_title_bar_format)
	{
		case 0: // full path
			filename = _viv_slot_current.fd.cFileName;
			break;

		case 1: // filename only
		default:
			filename = string_get_filename_part(_viv_slot_current.fd.cFileName);
			break;
			
		case 2: // none
			break;
	}
	
	// rc.17: a hidden status bar moves the failure line to the title
	// bar - the one strip every preset keeps. the line reads the same
	// state the panes do, and the next successful load rewrites the
	// title without it (the borrow clears itself).
	if (!_viv_status_hwnd)
	{
		if (_viv_status_failure_line(failure_buf))
		{
			// a failed load has no file on screen; the strip says why.
			filename = failure_buf;

			// and when the caption is gone too (the faceless three),
			// the view itself carries the line - the paint reads the
			// same state, so the repaint is what moves the face onto
			// the screen. the next successful load repaints over it.
			InvalidateRect(_viv_hwnd,0,FALSE);
		}
	}
	
	if (*filename)
	{
		string_cat(window_title,filename);
		string_cat_utf8(window_title," - ");
	}
		
	string_cat_utf8(window_title,localization_get_string(LOCALIZATION_ID_APP_NAME));
	
	SetWindowTextW(_viv_hwnd,window_title);
}
void _viv_on_size(void)
{
	if (!_viv_prevent_on_size)
	{
		// the minimized window runs no size sweep: the iconic client
		// is degenerate (zero, or a sliver the status and view-top
		// strips subtract into the negative), and the sweep would
		// clamp the zoom ladder against it and rewrite the view
		// anchors through a garbage render size (the sliver case
		// answers rw=1 / rh negative - nonzero, so the view guards
		// pass and the anchors land seventy-five image widths off).
		// every value the minimize leaves intact is the size data
		// the restore must answer with: the WM_SIZE the restore
		// itself sends re-runs this sweep against the real client.
		if (IsIconic(_viv_hwnd))
		{
			return;
		}
		
		// keep the zoom level inside the live ladder: a window resize changes
		// the best fit size and with it the reachable zoom range. (inside the
		// guard: fullscreen toggle intermediates must not re-clamp.)
		_viv_zoom_pos = _viv_clamp_zoom_pos(_viv_zoom_pos);
		
		RECT rect;
		int wide;
		int high;
		
		GetClientRect(_viv_hwnd,&rect);
		wide = rect.right - rect.left;
		high = rect.bottom - rect.top;

		if (!IsIconic(_viv_hwnd))
		{
			if (!_viv_is_fullscreen)
			{
				int is_maximized;
				
				is_maximized = _viv_is_window_maximized(_viv_hwnd);
				
				config_maximized = is_maximized;
				
				if (!is_maximized)
				{
					RECT window_rect;
					
					GetWindowRect(_viv_hwnd,&window_rect);
					
					config_wide = window_rect.right - window_rect.left;
					config_high = window_rect.bottom - window_rect.top;
				}
			}
		}
		
		// the one band: the menus own the left at their natural width and
		// the command cluster takes the rest - siblings at the same y, so
		// the view subtracts the strip once, after both surfaces lay out.
		if (_viv_menubar_high())
		{
			_viv_menubar_resize(_viv_menubar_strip_wide());
		}
		
		if (_viv_status_hwnd)
		{
			{
				int borders[3] = {0,0,0};
				int high;

				SendMessage(_viv_status_hwnd,SB_GETBORDERS,0,(LPARAM)borders);
				high = VIV_UI_SCALE(VIV_UI_STATUS_HIGH,os_logical_high,96) - borders[1] * 2;
				if (high < 1) high = 1;
				SendMessage(_viv_status_hwnd,SB_SETMINHEIGHT,(WPARAM)high,0);
			}
			SendMessage(_viv_status_hwnd,WM_SIZE,0,0);
			_viv_status_update();
			
			high -= _viv_get_status_high();
		}

		if (_viv_toolbar_high())
		{
			// the strip anchors beside the menus in the band (the layout owns
			// the x), so the height math only asks the strip how tall it is.
			_viv_toolbar_layout(wide);
		}

		// the band's own subtraction: once, whichever surface rides it.
		if (_viv_menubar_high() || _viv_toolbar_high())
		{
			high -= _viv_get_view_top();
		}
			zoomui_layout(wide,high);
		
		// the view restore divides by the image dimensions: an empty slot
		// (the startup WM_SIZE, every resize with no image open) must not
		// walk the block - the 0/0 read NaN, the (int) cast of it is
		// undefined, and the garbage view only clamped back by luck.
		// the anchors are zeroed with the slot; there is nothing to keep.
		if ((_viv_slot_current.image_wide) && (_viv_slot_current.image_high))
		{
		
			int rw;
			int rh;
			double new_view_x;
			double new_view_y;

			_viv_get_render_size(&rw,&rh);
		
			new_view_x = (int)(((_viv_view_ix * rw) / _viv_slot_current.image_wide) + 0.5) + (((_viv_dst_pos_x - 250) * (wide*2)) / 1000) - (wide / 2) - (rw / 2);
			new_view_y = (int)(((_viv_view_iy * rh) / _viv_slot_current.image_high) + 0.5) + (((_viv_dst_pos_y - 250) * (high*2)) / 1000) - (high / 2) - (rh / 2);
	
	debug_printf("RESTORE VIEW x %d y %d ix %d iy %d rw %d rh %d wide %d high %d\n",(int)(new_view_x),(int)(new_view_y),(int)_viv_view_ix,(int)_viv_view_iy,rw,rh,wide,high)		;
			_viv_view_set((int)new_view_x,(int)new_view_y,1);
		}

		_viv_toolbar_update_buttons();
	}
}
static HBITMAP _viv_paint_hbitmap = 0;
static HGDIOBJ _viv_paint_last_hbitmap = 0;
static int _viv_paint_wide = 0;
static int _viv_paint_high = 0;
HBRUSH _viv_dark_chrome_brush(int which)
{
	// the four chrome faces live in the shared theme cache now: the
	// indices map to face, line, muted and frame, so a theme or accent
	// flip re-skins every legacy dark surface for free.
	static const int tokens[4] = {VIV_TK_CHROME,VIV_TK_CHROME_LINE,VIV_TK_CHROME_MUTED,VIV_TK_FRAME};
	
	if ((which < 0) || (which > 3))
	{
		return 0;
	}
	
	return viv_theme_brush(tokens[which]);
}
// prepare the paint backbuffer for a client area of wide x high pixels.
// returns 1 when the caller should draw into _viv_paint_hdc instead of the screen dc.
int _viv_paint_begin(HDC hdc,int wide,int high)
{
	if (_viv_paint_hdc)
	{
		// reuse the existing bitmap when the client size has not changed.
		if ((wide == _viv_paint_wide) && (high == _viv_paint_high))
		{
			return 1;
		}
		
		// the size changed, discard the old bitmap.
		if (_viv_paint_last_hbitmap)
		{
			SelectObject(_viv_paint_hdc,_viv_paint_last_hbitmap);
			_viv_paint_last_hbitmap = 0;
		}
		
		DeleteObject(_viv_paint_hbitmap);
		_viv_paint_hbitmap = 0;
		
		_viv_paint_wide = 0;
		_viv_paint_high = 0;
	}
	else
	{
		_viv_paint_hdc = CreateCompatibleDC(hdc);
		
		if (!_viv_paint_hdc)
		{
			return 0;
		}
	}
	
	if ((wide <= 0) || (high <= 0))
	{
		return 0;
	}
	
	_viv_paint_hbitmap = CreateCompatibleBitmap(hdc,wide,high);
	
	if (!_viv_paint_hbitmap)
	{
		return 0;
	}
	
	_viv_paint_last_hbitmap = SelectObject(_viv_paint_hdc,_viv_paint_hbitmap);
	
	if (!_viv_paint_last_hbitmap)
	{
		DeleteObject(_viv_paint_hbitmap);
		_viv_paint_hbitmap = 0;
		
		return 0;
	}
	
	_viv_paint_wide = wide;
	_viv_paint_high = high;
	
	return 1;
}
// free the cached paint backbuffer.
void _viv_paint_kill(void)
{
	if (_viv_paint_hdc)
	{
		if (_viv_paint_last_hbitmap)
		{
			SelectObject(_viv_paint_hdc,_viv_paint_last_hbitmap);
			_viv_paint_last_hbitmap = 0;
		}
		
		DeleteDC(_viv_paint_hdc);
		_viv_paint_hdc = 0;
	}
	
	if (_viv_paint_hbitmap)
	{
		DeleteObject(_viv_paint_hbitmap);
		_viv_paint_hbitmap = 0;
	}
	
	_viv_paint_wide = 0;
	_viv_paint_high = 0;
}
// read the cached backbuffer out as top-down 32bpp bgra. the export
// harness pixel oracle (viv_export.c) calls this after the paint: the
// bitmap is selected into the paint dc, so it steps out for the
// getdibits call (getdibits refuses a selected bitmap) and back in
// after.
int _viv_paint_readback(BYTE *bits,int wide,int high)
{
	HDC screen_hdc;
	BITMAPINFO bmi;
	int ret;
	
	if ((!_viv_paint_hdc) || (!_viv_paint_hbitmap) || (_viv_paint_wide != wide) || (_viv_paint_high != high))
	{
		return 0;
	}
	
	screen_hdc = GetDC(0);
	
	if (!screen_hdc)
	{
		return 0;
	}
	
	ret = 0;
	
	if (_viv_paint_last_hbitmap)
	{
		SelectObject(_viv_paint_hdc,_viv_paint_last_hbitmap);
	}
	
	ZeroMemory(&bmi,sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = wide;
	bmi.bmiHeader.biHeight = -high; // top-down.
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	
	if (GetDIBits(screen_hdc,_viv_paint_hbitmap,0,high,bits,&bmi,DIB_RGB_COLORS) == high)
	{
		ret = 1;
	}
	
	if (_viv_paint_last_hbitmap)
	{
		_viv_paint_last_hbitmap = SelectObject(_viv_paint_hdc,_viv_paint_hbitmap);
	}
	
	ReleaseDC(0,screen_hdc);
	
	return ret;
}

void _viv_toggle_fullscreen(void)
{
	DWORD style;
	int old_rw;
	int old_rh;
	
	_viv_get_render_size(&old_rw,&old_rh);

	// the old code precomputed the whole 1024-entry ladder here, in the
	// windowed geometry with the 1:1 flag as the user left it, then threw
	// most of it away: the restore path never read the table, and the
	// fullscreen-fill search below needs exactly one boundary in it. the
	// render size is monotonic in the ladder position (the beta.8 ladder
	// walks and the wheel's own binary searches already rely on this), so
	// a binary search finds the same boundary with ~10 measurements
	// instead of 1024 - measured here, before anything changes, because
	// the answer is defined in the windowed geometry (the fill-window
	// offset after the resize is measured in the fullscreen geometry
	// instead, where it always was).
	if ((!_viv_is_fullscreen) && (config_fullscreen_fill_window))
	{
		RECT monitor_rect;
		int mon_wide;
		int mon_high;
		int backup_zoom_pos;
		int lo;
		int hi;
		
		os_MonitorRectFromWindow(_viv_hwnd,1,&monitor_rect);
		mon_wide = monitor_rect.right - monitor_rect.left;
		mon_high = monitor_rect.bottom - monitor_rect.top;
		
		backup_zoom_pos = _viv_zoom_pos;
		
		// find the first ladder position that outgrows the monitor.
		lo = 0;
		hi = _VIV_ZOOM_MAX; // exclusive
		
		while (lo < hi)
		{
			int mid;
			int rw;
			int rh;
			
			mid = lo + ((hi - lo) / 2);
			
			_viv_zoom_pos = mid;
			
			_viv_get_render_size(&rw,&rh);
			
			if ((rw > mon_wide) || (rh > mon_high))
			{
				hi = mid;
			}
			else
			{
				lo = mid + 1;
			}
		}
		
		_viv_zoom_pos = backup_zoom_pos;
		
		// the old scan kept the last position that fit (zero when not
		// even the first one did).
		_viv_fullscreen_zoom_offset = (lo > 0) ? (lo - 1) : 0;
		
		if (_viv_fullscreen_zoom_offset > _viv_zoom_pos)
		{
			_viv_fullscreen_zoom_offset = _viv_zoom_pos;
		}
	}
	else
	if (!_viv_is_fullscreen)
	{
		// entering fullscreen with the fill answer off: the offset starts
		// at zero (the fill-window search below may set it negative).
		_viv_fullscreen_zoom_offset = 0;
	}
				
	_viv_prevent_on_size = 1;

debug_printf("toggle fullscreen %d\n",!_viv_is_fullscreen);

	style = GetWindowLong(_viv_hwnd,GWL_STYLE);
	
	_viv_1to1 = 0;
	
	if (_viv_is_fullscreen)
	{
		// set before restore
		// otherwise get_render_size will return the wrong size.
		_viv_is_fullscreen = 0;

		if (config_show_caption)	
		{
			style |= WS_CAPTION;
		}
		else
		{
			style &= ~(WS_CAPTION);
		}
		
		if (config_show_thickframe)	
		{
			style |= WS_THICKFRAME;
		}
		else
		{
			style &= ~WS_THICKFRAME;
		}

		_viv_menubar_show(config_show_menu);
		
		_viv_status_show(config_show_status);
		_viv_controls_show(config_show_controls);
		_viv_queue_hide();
		_viv_zoomui_update();
		
		SetWindowLong(_viv_hwnd,GWL_STYLE,style);

		SetWindowPos(_viv_hwnd,HWND_TOP,_viv_fullscreen_rect.left,_viv_fullscreen_rect.top,_viv_fullscreen_rect.right - _viv_fullscreen_rect.left,_viv_fullscreen_rect.bottom - _viv_fullscreen_rect.top,SWP_FRAMECHANGED|SWP_NOACTIVATE|SWP_NOCOPYBITS);
	
		// the windowed restore takes the round corners back (the theme
		// re-apply carries its own fullscreen guard; this is the
		// transition's own bookkeeping).
		os_window_corner_round(_viv_hwnd,1);
	
		if (_viv_fullscreen_is_maxed)
		{	
			ShowWindow(_viv_hwnd,SW_MAXIMIZE);
		}
		
		_viv_zoom_pos += _viv_fullscreen_zoom_offset;
		_viv_zoom_pos = _viv_clamp_zoom_pos(_viv_zoom_pos);
	}
	else
	{
		RECT monitor_rect;
			
		// set fullscreen before we resize.
		_viv_is_fullscreen = 1;
			
		os_MonitorRectFromWindow(_viv_hwnd,1,&monitor_rect);
		
		SetWindowLong(_viv_hwnd,GWL_STYLE,style & ~(WS_CAPTION|WS_THICKFRAME));
		
		// the capture must answer both maximized truths and both
		// geometry sources: IsZoomed reports false for a window that
		// sits minimized with the WPF_RESTORETOMAXIMIZED placement,
		// and the iconic GetWindowRect parks at -32000 with a sliver
		// size - the fullscreen exit would then restore the window
		// to that garbage rect. a minimized window answers from its
		// placement instead; the live window keeps the rc.6 dance
		// (de-maximize, then capture the windowed rect).
		if (IsIconic(_viv_hwnd))
		{
			WINDOWPLACEMENT wp;
			
			wp.length = sizeof(WINDOWPLACEMENT);
			
			_viv_fullscreen_is_maxed = 0;
			
			if (GetWindowPlacement(_viv_hwnd,&wp))
			{
				_viv_fullscreen_is_maxed = ((wp.flags & WPF_RESTORETOMAXIMIZED) != 0);
				
				_viv_fullscreen_rect = wp.rcNormalPosition;
			}
		}
		else
		{
			_viv_fullscreen_is_maxed = _viv_is_window_maximized(_viv_hwnd);
			
			if (_viv_fullscreen_is_maxed)
			{
				ShowWindow(_viv_hwnd,SW_SHOWNORMAL);
			}
			
			GetWindowRect(_viv_hwnd,&_viv_fullscreen_rect);
		}
		
		_viv_menubar_show(0);
		_viv_status_show(0);
		_viv_controls_show(0);
		_viv_queue_hide();
		_viv_zoomui_update();

		SetWindowPos(_viv_hwnd,HWND_TOP,monitor_rect.left,monitor_rect.top,monitor_rect.right - monitor_rect.left,monitor_rect.bottom - monitor_rect.top,SWP_FRAMECHANGED|SWP_NOACTIVATE|SWP_NOCOPYBITS);

		// the fullscreen window answers the sharp corners: the round
		// preference the win11 chrome carries would clip the image at
		// the four corners of a monitor-covering window.
		os_window_corner_round(_viv_hwnd,0);

		_viv_prevent_on_deactivate = 1;

		// create a dummy fullscreen window and destroy it immediately
		// this window is created fullscreen correctly, and when our normal window gains focus it will keep the fullscreen setting (no taskbar)
		// without this dummy window, sometimes the taskbar will not disappear.
		
		{
			HWND fullscreen_hwnd;
			
			// Initialize global strings
			os_RegisterClassEx(
				0,
				_viv_fullscreen_proc,
				0,
				LoadCursor(NULL,IDC_ARROW),
				(HBRUSH)(COLOR_BTNFACE+1),
				"_VIV_FULLSCREEN",
				0);

			fullscreen_hwnd = os_CreateWindowEx(
				0,
				"_VIV_FULLSCREEN",
				localization_get_string(LOCALIZATION_ID_APP_NAME),
				WS_POPUP|WS_VISIBLE,
				monitor_rect.left,monitor_rect.top,monitor_rect.right - monitor_rect.left,monitor_rect.bottom - monitor_rect.top,
				0,0,os_hinstance,NULL);

			SetForegroundWindow(fullscreen_hwnd);

			DestroyWindow(fullscreen_hwnd);
		}

		// find zoom offset (the fill-window half; the fullscreen-fill half
		// answered before the resize, in the windowed geometry it is defined
		// in). the window has already resized, so the measurements here see
		// the fullscreen state - the same state the old post-resize scan
		// saw. binary search: the render size is monotonic in the ladder
		// position, so ~10 measurements find the boundary the 1024-entry
		// walk found.
		if ((!config_fullscreen_fill_window) && (config_fill_window))
		{
			int backup_zoom_pos;
			int lo;
			int hi;
			
			backup_zoom_pos = _viv_zoom_pos;
			
			// find the first ladder position that outgrows the render size
			// the user was looking at.
			lo = 0;
			hi = _VIV_ZOOM_MAX; // exclusive
			
			while (lo < hi)
			{
				int mid;
				int rw;
				int rh;
				
				mid = lo + ((hi - lo) / 2);
				
				_viv_zoom_pos = mid;
				
				_viv_get_render_size(&rw,&rh);
				
				if ((rw > old_rw) || (rh > old_rh))
				{
					hi = mid;
				}
				else
				{
					lo = mid + 1;
				}
			}
			
			_viv_zoom_pos = backup_zoom_pos;
			
			// the old scan kept the last position that fit (zero when not
			// even the first one did).
			_viv_fullscreen_zoom_offset = (lo > 0) ? -(lo - 1) : 0;
			
			if (_viv_fullscreen_zoom_offset < -(_VIV_ZOOM_MAX-1-_viv_zoom_pos))
			{
				_viv_fullscreen_zoom_offset = -(_VIV_ZOOM_MAX-1-_viv_zoom_pos);
			}
		}
		
//			debug_printf("ZOOM OFFSET %d\n",_viv_fullscreen_zoom_offset);
	
		_viv_zoom_pos -= _viv_fullscreen_zoom_offset;
		_viv_zoom_pos = _viv_clamp_zoom_pos(_viv_zoom_pos);
		
		_viv_prevent_on_deactivate = 0;
	}
	
	_viv_prevent_on_size = 0;

	_viv_on_size();
	
//	InvalidateRect(_viv_hwnd,0,FALSE);

	// update mouseover
	// so we show the cursor corectly in
	// _viv_update_show_cursor
	{
		POINT cursor_pt;
		HWND hwnd_mouseover;
		int is_mouseover;
		
		GetCursorPos(&cursor_pt);
		is_mouseover = 0;
		
		hwnd_mouseover = WindowFromPoint(cursor_pt);
		if (hwnd_mouseover == _viv_hwnd)
		{
			RECT client_rect;
			
			ScreenToClient(_viv_hwnd,&cursor_pt);
			
			GetClientRect(_viv_hwnd,&client_rect);
			
			if (PtInRect(&client_rect,cursor_pt))
			{
				is_mouseover = 1;
			}
		}
		
		_viv_is_mouseover = is_mouseover;
	}

	_viv_update_show_cursor();
}
static HFONT _viv_menu_font_handle = 0; // the cached menu bar font
static int _viv_menu_font_dpi = 0; // the dpi the menu bar font was created for
// the menu bar font: the system menu font at the window's current dpi,
// cached until the dpi or the theme changes. freed with the process.
HFONT _viv_menu_font(void)
{
	if ((!_viv_menu_font_handle) || (_viv_menu_font_dpi != os_logical_high))
	{
		LOGFONTW lf;
		
		if (_viv_menu_font_handle)
		{
			DeleteObject(_viv_menu_font_handle);
			
			_viv_menu_font_handle = 0;
		}
		
		if (os_menu_font(&lf))
		{
			lf.lfHeight = -VIV_UI_SCALE(VIV_UI_MENU_FONT_DIP2,os_logical_high,192);
			lf.lfWidth = 0;
			lf.lfWeight = FW_NORMAL;
			_viv_menu_font_handle = CreateFontIndirectW(&lf);
			
			_viv_menu_font_dpi = os_logical_high;
		}
	}
	
	return _viv_menu_font_handle;
}
// row and number fonts share the menu cache's explicit drop lifecycle.
// fixed-pitch digits avoid a changing frame count or percentage shifting
// its column. the font mapper supplies a system fallback if needed.
static HFONT _viv_ui_fonts[VIV_UI_FONT_COUNT];
static int _viv_ui_font_dpi = 0;
static int _viv_ui_font_dpi_y = 0;

static void _viv_ui_fonts_drop(void)
{
	int role;

	for (role=0; role<VIV_UI_FONT_COUNT; role++)
	{
		if (_viv_ui_fonts[role])
		{
			DeleteObject(_viv_ui_fonts[role]);
			_viv_ui_fonts[role] = 0;
		}
	}
	_viv_ui_font_dpi = 0;
	_viv_ui_font_dpi_y = 0;
}

HFONT _viv_ui_font(int role)
{
	static const wchar_t face_name[] = L"Consolas";
	LOGFONTW lf;
	int dip2;

	if ((role < 0) || (role >= VIV_UI_FONT_COUNT))
	{
		return 0;
	}

	if ((_viv_ui_font_dpi != os_logical_wide) || (_viv_ui_font_dpi_y != os_logical_high))
	{
		_viv_ui_fonts_drop();
		_viv_ui_font_dpi = os_logical_wide;
		_viv_ui_font_dpi_y = os_logical_high;
	}

	if ((!_viv_ui_fonts[role]) && (os_menu_font(&lf)))
	{
		dip2 = (role == VIV_UI_FONT_TOOLBAR) ? VIV_UI_TOOLBAR_FONT_DIP2 : VIV_UI_STATUS_FONT_DIP2;
		if (role == VIV_UI_FONT_PERCENT) dip2 = VIV_UI_PERCENT_FONT_DIP2;
		lf.lfHeight = -VIV_UI_SCALE(dip2,os_logical_high,192);
		lf.lfWidth = 0;
		lf.lfWeight = FW_NORMAL;
		lf.lfUnderline = role == VIV_UI_FONT_LINK;
		if ((role == VIV_UI_FONT_NUMBER) || (role == VIV_UI_FONT_PERCENT))
		{
			lf.lfCharSet = DEFAULT_CHARSET;
			lf.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
			os_copy_memory(lf.lfFaceName,face_name,sizeof(face_name));
		}
		_viv_ui_fonts[role] = CreateFontIndirectW(&lf);
	}

	return _viv_ui_fonts[role] ? _viv_ui_fonts[role] : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

// Align the status facts and filename on a shared baseline.
void _viv_ui_text_rect(HDC hdc,RECT *rect)
{
	TEXTMETRICW current;
	TEXTMETRICW reference;
	HGDIOBJ old_font;
	int baseline;
	int valid;

	if (!GetTextMetricsW(hdc,&current)) return;
	old_font = SelectObject(hdc,_viv_ui_font(VIV_UI_FONT_STATUS));
	valid = GetTextMetricsW(hdc,&reference);
	if (old_font) SelectObject(hdc,old_font);
	if (!valid) return;

	baseline = rect->top + ((rect->bottom - rect->top - reference.tmHeight) / 2) + reference.tmAscent;
	baseline -= current.tmAscent;
	if (baseline > rect->bottom - current.tmHeight) baseline = rect->bottom - current.tmHeight;
	if (baseline > rect->top) rect->top = baseline;
}

// drop the cached menu font (the dpi or the theme changed: the system
// metrics may have followed).
void _viv_menu_font_drop(void)
{
	if (_viv_menu_font_handle)
	{
		DeleteObject(_viv_menu_font_handle);
		
		_viv_menu_font_handle = 0;
	}
	
	_viv_menu_font_dpi = 0;
	_viv_ui_fonts_drop();
}
// apply the dark chrome to the main window: frame (title bar), status bar
// and zoom controls. the menu theme was set app wide before the first
// window was created (os_dark_set_app_mode).
void _viv_apply_dark_mode(int repaint)
{
	int dark;
	DWORD menu_pid;
	
	dark = _viv_is_dark();
	
	// the token layer re-resolves before anything repaints from it: the
	// cached brushes follow the flip (every surface that paints through
	// viv_theme_brush rides this, and the auto flip paths used to leave
	// the cache on the old palette - the half-skinned ui the field kept
	// catching).
	viv_theme_refresh();
	
	{
		HWND menu_hwnd;

		// the #32768 class holds a token brush; the refresh just deleted
		// it. an open popup would erase with a dead handle - re-install
		// now (every menu open re-installs it again anyway).
		menu_hwnd = FindWindowW(L"#32768",0);

		// same-process only: the class name is shared by every menu
		// on the desktop (see _viv_menu_popup_theme).
		if ((menu_hwnd) && (GetWindowThreadProcessId(menu_hwnd,&menu_pid)) && (menu_pid == GetCurrentProcessId()))
		{
			SetClassLongPtrW(menu_hwnd,GCLP_HBRBACKGROUND,(LONG_PTR)viv_theme_brush(VIV_TK_FACE));
		}
	}
	
	os_dark_titlebar(_viv_hwnd,dark);
	
	// windows 11 chrome: rounded corners, a caption color that matches
	// the canvas and the palette's caption text. a silent no-op on
	// windows 10 and older.
	os_window_modern_chrome(_viv_hwnd,_viv_windowed_background(),viv_theme_color(VIV_TK_TEXT));
	
	// the fullscreen policy rides the same re-apply: a theme flip during
	// fullscreen must not bring the round corners back over the
	// monitor-covering window.
	if (_viv_is_fullscreen)
	{
		os_window_corner_round(_viv_hwnd,0);
	}
	
	// the common controls follow the immersive dark flag per window:
	// flag the control windows too so the status bar and the toolbars
	// retheme natively (pre windows 10 1903 the flags are no-ops and the
	// owner drawn panes / our strip painting carry the dark ui alone).
	if (_viv_status_hwnd)
	{
		os_dark_titlebar(_viv_status_hwnd,dark);
		
		// the status bar follows the theme both ways: the dark explorer
		// class in the dark ui, the light class back on the flip (the bar
		// would otherwise keep carrying the dark class in the light ui).
		if (dark)
		{
			os_dark_window_theme(_viv_status_hwnd);
		}
		else
		{
			os_light_window_theme(_viv_status_hwnd);
		}
		
		_viv_status_tooltip_apply_colors();

		InvalidateRect(_viv_status_hwnd,0,FALSE);
	}
	
	// the strip repaints through its own latch (the metrics are theme
	// independent, so a flip never re-measures).
	_viv_toolbar_set_dark(dark);
	_viv_queue_theme_changed();
	
	// the remade menu bar repaints on the flip: its layout is theme
	// independent, so no re-measure and no owner draw toggling.
	_viv_menubar_repaint();
	
	// the strip metrics are theme independent: the on size sweep right
	// below re-lays the strip against the current client width.
	_viv_on_size();
	
	// the open dialogs re-theme live: the options dialog is usually on
	// screen when its own dark mode combo changes the setting.
	_viv_dark_dialogs_refresh();
	
	// retheme the menu bar: a frame change repaints the non client area
	// after the app mode switch (the menus retheme on the next open).
	SetWindowPos(_viv_hwnd,0,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
	
	zoomui_set_dark(dark);
	
	if ((_viv_pixel_chip_hwnd) && (_viv_pixel_chip_tracking))
	{
		InvalidateRect(_viv_pixel_chip_hwnd,0,FALSE);
	}
	
	// every flip repaints the whole window: the per-control
	// InvalidateRect calls above cover their own windows, but a flip
	// that lands between partial paints left stale light pixels on the
	// rebar strip and the client canvas (the field report: the white
	// band right of the toolbar until a manual resize or refresh). the
	// startup call is free - nothing has painted yet.
	InvalidateRect(_viv_hwnd,0,FALSE);
	
	if (repaint)
	{
		// forced repaint callers also sweep the children now instead of
		// waiting for the message loop. the frame joins the sweep: without
		// rdw_frame the official semantics keep the non client area out of
		// the immediate update, the pending wm_ncpaint gets consumed without
		// painting, the dark gap fill that lives in that message never runs
		// and the menu bar keeps the system light strip until a manual resize
		// or refresh - the white band the field caught on the flip.
		RedrawWindow(_viv_hwnd,0,0,RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN | RDW_FRAME);
	}
}
int _viv_is_window_maximized(HWND hwnd)
{
	// are we minimized with the WPF_RESTORETOMAXIMIZED flag set?
	if (IsIconic(hwnd))
	{
		WINDOWPLACEMENT wp;

		// IsZoomed does not work when the window is minimized.
		// its ok to use GetWindowPlacement here as we do not touch the normal rect.
		wp.length = sizeof(WINDOWPLACEMENT);
		GetWindowPlacement(hwnd,&wp);

		if (wp.flags & WPF_RESTORETOMAXIMIZED)
		{
			return 1;
		}
	}

	if (IsZoomed(hwnd))
	{
		return 1;
	}

	return 0;
}
void _viv_update_ontop(void)
{
	int is_top_most;
	
	is_top_most = 0;
	
	switch(config_ontop)
	{
		case 1:
			is_top_most = 1;
			break;
			
		case 2:
			is_top_most = (_viv_is_slideshow) || ((_viv_slot_current.frame_count > 1) && (_viv_animation_play));
			break;
	}

	SetWindowPos(_viv_hwnd,is_top_most ? HWND_TOPMOST : HWND_NOTOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
}
void _viv_update_prevent_sleep(void)
{
	BYTE _is_prevent_sleep;
	
	_is_prevent_sleep = 0;
	
	if (config_prevent_sleep)
	{
		if ((_viv_is_slideshow) || (_viv_is_animation_timer))
		{
			_is_prevent_sleep = 1;
		}
	}
	
	// _is_prevent_sleep changed?
	if (!!_viv_is_prevent_sleep != !!_is_prevent_sleep)
	{
		if (os_SetThreadExecutionState)
		{	
			os_SetThreadExecutionState(_is_prevent_sleep ? (ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED) : ES_CONTINUOUS);
		}
		
		_viv_is_prevent_sleep = _is_prevent_sleep;
	}
}
void _viv_status_show(int show)
{
	if (show)
	{
		if (!_viv_status_hwnd)
		{
			// WS_EX_COMPOSITED stops flickering issues
			_viv_status_hwnd = os_CreateWindowEx(
				WS_EX_COMPOSITED,
				STATUSCLASSNAMEA,
				"",
				WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_CHILD | SBARS_SIZEGRIP | WS_VISIBLE,
				0,0,0,0,
				_viv_hwnd,(HMENU)VIV_ID_STATUS,os_hinstance,NULL);
				
			_viv_old_status_proc = os_set_window_proc(_viv_status_hwnd,_viv_status_proc);
			
			// the strip rides the menu font (the toolbar and the menu bar
			// ride it too): an unpinned bar runs on whatever the common
			// control defaults to, which scales but does not match the
			// strip basis. the pane paint, the pane width measurement and
			// the in-place zoom editor all read the font back through
			// wm_getfont, so one pin fixes them together.
			SendMessage(_viv_status_hwnd,WM_SETFONT,(WPARAM)_viv_ui_font(VIV_UI_FONT_STATUS),MAKELPARAM(TRUE,0));
			
			// a fresh bar starts with empty panes: flush the text store
			// (handles can be recycled, so the identity check alone is not
			// enough).
			os_zero_memory(_viv_status_part_text,sizeof(_viv_status_part_text));
			
			// pick up the current dark flags: the bar can be created long
			// after the last theme switch.
			if (_viv_is_dark())
			{
				os_dark_titlebar(_viv_status_hwnd,1);
				
				os_dark_window_theme(_viv_status_hwnd);
			}
		}
	}
	else
	{
		if (_viv_status_hwnd)
		{
			if (_viv_status_tooltip_hwnd)
			{
				DestroyWindow(_viv_status_tooltip_hwnd);
				_viv_status_tooltip_hwnd = NULL;
			}
			DestroyWindow(_viv_status_hwnd);

			_viv_status_hwnd = 0;

			os_zero_memory(_viv_status_part_text,sizeof(_viv_status_part_text));
		}	
	}
	
	_viv_on_size();
	
	// rc.17: the borrow follows the bar live - hiding the strip moves
	// the failure line into the title the same moment.
	_viv_update_title();
}
void _viv_controls_show(int show)
{
	if (show)
	{
		if (!_viv_toolbar_high())
		{
			// the remade strip: one self drawn window, the comctl toolbar,
			// its image list and the pinned widths are gone.
			_viv_toolbar_create(_viv_hwnd);
		}
	}
	else
	{
		_viv_toolbar_destroy();
	}

	_viv_on_size();
}
// the playlist position of the loaded file, for the index pane. the
// walk is deliberately uncached: reorder, add and delete all move the
// names around and a name-keyed cache has no cheap invalidation
// channel, so it served stale indices after a shuffle. one string
// compare per entry on an event driven status update is not a per
// frame cost - the list can simply be walked every time.
static int _viv_status_nav_index(void)
{
	_viv_playlist_t *item;
	int index;

	if (_viv_playlist_count <= 1)
	{
		return 0;
	}

	index = 1;

	for(item=_viv_playlist_start;item;item=item->next,index++)
	{
		if (string_compare(item->fd.cFileName,_viv_slot_current.fd.cFileName) == 0)
		{
			return index;
		}
	}

	return 0;
}

// the frame pane's text: the counter alone (or the countdown when the
// frame-minus mode is on). the full update, the frame-level fast path
// and the layout's ceiling measurement share the builder - the
// readers can never drift apart. frame_pos_forced -1 reads the live
// position; the layout passes the frame count so the pane is measured
// at the widest text the mode will ever show.
static void _viv_status_frame_text_at(wchar_t *frame_buf,int frame_pos_forced)
{
	wchar_t widebuf[STRING_SIZE];
	wchar_t highbuf[STRING_SIZE];
	
	if (_viv_slot_current.frame_count > 1)
	{
		int frame_pos;
		
		string_format_number(highbuf,_viv_slot_current.frame_count);

		string_copy_utf8_string(frame_buf,(const utf8_t *)"");
		
		if (config_frame_minus)
		{
			frame_pos = (frame_pos_forced >= 0) ? frame_pos_forced : (_viv_slot_current.frame_count - (_viv_frame_position));
			string_cat_utf8(frame_buf,(const utf8_t *)"- ");
		}
		else
		{
			frame_pos = (frame_pos_forced >= 0) ? frame_pos_forced : (_viv_frame_position + 1);
		}

		string_format_number(widebuf,frame_pos);
		
		string_cat(frame_buf,widebuf);
		string_cat_utf8(frame_buf,(const utf8_t *)" / ");
		string_cat(frame_buf,highbuf);
	}
	else
	{
		string_copy_utf8_string(frame_buf,(const utf8_t *)"");
	}
}

// the live-position reader: the shared builder with no override.
static void _viv_status_frame_text(wchar_t *frame_buf)
{
	_viv_status_frame_text_at(frame_buf,-1);
}

// the animation tick's pane: the frame counter is the only text that
// changes per frame, and the full rebuild (nine buffers, the locale
// date formatting, the measurements, the SETPARTS) used to run at the
// frame rate - the field report read it as the whole toolbar going
// sluggish. the fast path rebuilds the one pane and pays the layout
// level only when the text outgrows the pane the layout gave it.
static int _viv_status_frame_pane = -1;
static int _viv_status_frame_wide = 0;

void _viv_status_update_frame(void)
{
	wchar_t frame_buf[STRING_SIZE];
	HDC hdc;
	
	if ((!_viv_status_hwnd) || (_viv_status_frame_pane < 0))
	{
		return;
	}
	
	_viv_status_frame_text(frame_buf);
	
	if (!(*frame_buf))
	{
		return;
	}
	
	hdc = GetDC(_viv_status_hwnd);
	if (hdc)
	{
		HFONT hfont;
		
		hfont = _viv_ui_font(VIV_UI_FONT_NUMBER);
		if (hfont)
		{
			SIZE size;
			HGDIOBJ last_font;
			
			last_font = SelectObject(hdc,hfont);
			
			if (GetTextExtentPoint32(hdc,frame_buf,string_get_length(frame_buf),&size))
			{
				int frame_wide;
				
				frame_wide = size.cx + VIV_UI_SCALE(VIV_UI_PAD * 2,os_logical_wide,96);
				
				// the safety net (and any growth): the layout sizes the
				// pane to the counter's ceiling now, so this fallback never
				// fires mid-play - it stays for a font changing under a
				// live pane and whatever the future grows into the pane.
				if (frame_wide > _viv_status_frame_wide)
				{
					_viv_status_update();
				}
				else
				{
					_viv_status_set(_viv_status_frame_pane,frame_buf);
				}
			}
			
			SelectObject(hdc,last_font);
		}
		
		ReleaseDC(_viv_status_hwnd,hdc);
	}
}

// the frame pane's live index, for the click that toggles the
// numbering direction: the pane count changed when the date pane was
// born (the old parts-minus-two arithmetic landed the toggle on the
// date pane - clicking the date flipped a counter nothing showed, and
// a still image silently wrote the mode to the ini). -1 answers
// "the layout dropped the frame pane" and the click is a no-op.
int _viv_status_frame_pane_index(void)
{
	return _viv_status_frame_pane;
}
// semantic order, independent of the live comctl pane indexes. the
// fact strip: the file position, the dimensions and the frame counter
// are the facts; the message rides the flexible pane. the zoom left
// for the command bar's cluster (one home for the value), the date
// left for the properties dialog, and the pixel pair left for the
// chip that follows the cursor - a hover fact never owned a pane.
enum
{
	_VIV_STATUS_FILE,
	_VIV_STATUS_INDEX,
	_VIV_STATUS_PRELOAD,
	_VIV_STATUS_MESSAGE,
	_VIV_STATUS_FRAME,
	_VIV_STATUS_DIMENSION,
	_VIV_STATUS_ROLE_COUNT
};

static int _viv_status_roles[_VIV_STATUS_PART_MAX];
static int _viv_status_file_pane = -1;
static int _viv_status_index_pane = -1;

static int _viv_status_info_width(void)
{
	return VIV_UI_SCALE(32,os_logical_wide,96);
}

static void _viv_status_file_rects(RECT *rects)
{
	int split;
	SetRectEmpty(&rects[_VIV_STATUS_INFO_TOOL]);
	SetRectEmpty(&rects[_VIV_STATUS_LINK_TOOL]);
	if (!_viv_status_hwnd || _viv_status_file_pane < 0 || !*_viv_slot_current.fd.cFileName ||
		!SendMessage(_viv_status_hwnd,SB_GETRECT,_viv_status_file_pane,(LPARAM)&rects[_VIV_STATUS_INFO_TOOL]))
		return;
	rects[_VIV_STATUS_LINK_TOOL] = rects[_VIV_STATUS_INFO_TOOL];
	split = rects[_VIV_STATUS_INFO_TOOL].left + _viv_status_info_width();
	if (split > rects[_VIV_STATUS_INFO_TOOL].right) split = rects[_VIV_STATUS_INFO_TOOL].right;
	rects[_VIV_STATUS_INFO_TOOL].right = split;
	rects[_VIV_STATUS_LINK_TOOL].left = split;
}

int _viv_status_file_command_at(POINT point)
{
	RECT rects[_VIV_STATUS_TOOL_COUNT];
	_viv_status_file_rects(rects);
	if (PtInRect(&rects[_VIV_STATUS_INFO_TOOL],point)) return VIV_ID_FILE_PROPERTIES;
	if (PtInRect(&rects[_VIV_STATUS_LINK_TOOL],point)) return VIV_ID_FILE_OPEN_FILE_LOCATION;
	if (_viv_status_index_pane >= 0 && _viv_status_hwnd)
	{
		RECT idx_rc;
		if (SendMessage(_viv_status_hwnd,SB_GETRECT,_viv_status_index_pane,(LPARAM)&idx_rc) && PtInRect(&idx_rc,point))
			return VIV_ID_VIEW_QUEUE;
	}
	return 0;
}

static void _viv_status_tooltip_apply_colors(void)
{
	if (_viv_status_tooltip_hwnd)
	{
		int dark = _viv_is_dark();
		SendMessage(_viv_status_tooltip_hwnd,TTM_SETTIPBKCOLOR,dark ? viv_theme_color(VIV_TK_FACE) : GetSysColor(COLOR_INFOBK),0);
		SendMessage(_viv_status_tooltip_hwnd,TTM_SETTIPTEXTCOLOR,dark ? viv_theme_color(VIV_TK_TEXT) : GetSysColor(COLOR_INFOTEXT),0);
	}
}

static void _viv_status_tooltip_sync(void)
{
	RECT rects[_VIV_STATUS_TOOL_COUNT];
	int i;

	if (!_viv_status_tooltip_hwnd)
	{
		_viv_status_tooltip_hwnd = os_CreateWindowEx(WS_EX_TOPMOST,TOOLTIPS_CLASSA,"",
			WS_POPUP | TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,
			_viv_status_hwnd,NULL,os_hinstance,NULL);
		if (!_viv_status_tooltip_hwnd) return;
		for (i=0; i<_VIV_STATUS_TOOL_COUNT; i++)
		{
			TOOLINFOW tool = {0};
			tool.cbSize = sizeof(tool);
			tool.uFlags = TTF_SUBCLASS;
			tool.hwnd = _viv_status_hwnd;
			tool.uId = (UINT_PTR)i;
			tool.lpszText = LPSTR_TEXTCALLBACKW;
			SendMessageW(_viv_status_tooltip_hwnd,TTM_ADDTOOLW,0,(LPARAM)&tool);
		}
	}

	_viv_status_tooltip_apply_colors();
	SendMessage(_viv_status_tooltip_hwnd,TTM_SETMAXTIPWIDTH,0,VIV_UI_SCALE(480,os_logical_wide,96));
	_viv_status_file_rects(rects);
	string_copy_utf8_string(_viv_status_info_tip,localization_get_string(LOCALIZATION_ID_TOOLBAR_IMAGE_INFO));
	for (i=0; i<_VIV_STATUS_TOOL_COUNT; i++)
	{
		TOOLINFOW tool = {0};
		tool.cbSize = sizeof(tool);
		tool.hwnd = _viv_status_hwnd;
		tool.uId = (UINT_PTR)i;
		tool.rect = rects[i];
		SendMessageW(_viv_status_tooltip_hwnd,TTM_NEWTOOLRECTW,0,(LPARAM)&tool);
	}
}

// The layout and text store share one role map. Optional readouts give way
// before the filename. A nonempty message reserves a compact readable pane.
static int _viv_status_layout_parts(int *widths,int avail_wide,int min_file,int *edges,int *roles)
{
	int role;
	int count;
	int total;
	int edge;

	if (avail_wide < 0)
	{
		avail_wide = 0;
	}

	if (widths[_VIV_STATUS_FILE] > avail_wide) widths[_VIV_STATUS_FILE] = avail_wide;
	if (min_file > widths[_VIV_STATUS_FILE]) min_file = widths[_VIV_STATUS_FILE];
	if (widths[_VIV_STATUS_MESSAGE] > avail_wide / 3) widths[_VIV_STATUS_MESSAGE] = avail_wide / 3;
	if (widths[_VIV_STATUS_MESSAGE] > avail_wide - min_file) widths[_VIV_STATUS_MESSAGE] = avail_wide - min_file;

	if (widths[_VIV_STATUS_PRELOAD] > avail_wide / 4)
	{
		widths[_VIV_STATUS_PRELOAD] = avail_wide / 4;
	}

	for (;;)
	{
		count = 2; // message and resolution always have a pane.
		total = 0;

		for (role=0; role<_VIV_STATUS_ROLE_COUNT; role++)
		{
			total += widths[role];
			if ((widths[role]) && (role != _VIV_STATUS_MESSAGE) && (role != _VIV_STATUS_DIMENSION))
			{
				count++;
			}
		}

		if ((total <= avail_wide) && (count <= _VIV_STATUS_PART_MAX))
		{
			break;
		}

		if (widths[_VIV_STATUS_FRAME])
		{
			widths[_VIV_STATUS_FRAME] = 0;
		}
		else
		{
			break;
		}
	}

	// the new index is optional on a narrow window; failure/message text
	// keeps the flexible pane, even when its visible width becomes zero.
	if (total > avail_wide)
	{
		total -= widths[_VIV_STATUS_INDEX];
		widths[_VIV_STATUS_INDEX] = 0;
	}

	if (total > avail_wide)
	{
		int trim;

		trim = total - avail_wide;
		if (trim > widths[_VIV_STATUS_PRELOAD])
		{
			trim = widths[_VIV_STATUS_PRELOAD];
		}
		widths[_VIV_STATUS_PRELOAD] -= trim;
		total -= trim;
	}

	if (total > avail_wide)
	{
		int trim = total - avail_wide;
		if (trim > widths[_VIV_STATUS_FILE] - min_file) trim = widths[_VIV_STATUS_FILE] - min_file;
		widths[_VIV_STATUS_FILE] -= trim;
		total -= trim;
	}

	if (total > avail_wide)
	{
		// the last pane: the resolution still pins to the right via -1.
		widths[_VIV_STATUS_DIMENSION] -= total - avail_wide;
		total = avail_wide;
	}
	widths[_VIV_STATUS_MESSAGE] += avail_wide - total;

	count = 0;
	edge = 0;
	for (role=0; role<_VIV_STATUS_ROLE_COUNT; role++)
	{
		if ((!widths[role]) && (role != _VIV_STATUS_MESSAGE) && (role != _VIV_STATUS_DIMENSION))
		{
			continue;
		}

		// leave room for the dimension pane even if a future candidate
		// accidentally escapes the width/budget sweep above.
		if ((role < _VIV_STATUS_DIMENSION) && (count >= _VIV_STATUS_PART_MAX - 1))
		{
			continue;
		}
		if (count >= _VIV_STATUS_PART_MAX)
		{
			break;
		}

		edge += widths[role];
		edges[count] = (role == _VIV_STATUS_DIMENSION) ? -1 : edge;
		roles[count] = role;
		count++;
	}

	return count;
}

// the fact panes' draw-side layout width: the painter answers DrawTextW, so
// the measurement rides the same call - the rc.7 probe measured the two
// engines identical on the runner, and this keeps the pane wide enough by
// construction regardless; the slack stays as the pane-inset fuse.
static int _viv_status_text_wide(HDC hdc,const wchar_t *text)
{
	RECT rect;

	if ((!hdc) || (!*text))
	{
		return 0;
	}

	rect.left = rect.top = 0;
	rect.right = rect.bottom = 32767;
	DrawTextW(hdc,text,-1,&rect,DT_LEFT|DT_TOP|DT_SINGLELINE|DT_NOPREFIX|DT_CALCRECT);

	return rect.right - rect.left;
}

void _viv_status_update(void)
{
	_viv_queue_sync_current();
	if (_viv_status_hwnd)
	{
		int part_array[_VIV_STATUS_PART_MAX];
		int widths[_VIV_STATUS_ROLE_COUNT];
		const wchar_t *texts[_VIV_STATUS_ROLE_COUNT];
		int part_count;
		int parti;
		int index_wide;
		int file_wide = 0;
		const wchar_t *filename = string_get_filename_part(_viv_slot_current.fd.cFileName);
		int nav_index;
		wchar_t index_buf[STRING_SIZE];
		RECT rect;
		wchar_t widebuf[STRING_SIZE];
		wchar_t highbuf[STRING_SIZE];
		wchar_t dimension_buf[STRING_SIZE];
		wchar_t frame_buf[STRING_SIZE];
		wchar_t preload_buf[STRING_SIZE];
		HDC hdc;
		int dimension_wide;
		int frame_wide;
		int preload_wide;
		int minwide;
		int index_total = 0;
		int min_file = 0;
		int message_wide = 0;
		int borders[3] = {0,0,0};
		const wchar_t *text;
		wchar_t text_buf[STRING_SIZE];

		GetClientRect(_viv_status_hwnd,&rect);
		SendMessage(_viv_status_hwnd,SB_GETBORDERS,0,(LPARAM)borders);
		
		*index_buf = 0;
		index_total = 0;
		{
			int q_pos = 0, q_total = 0;
			if (_viv_queue_get_position(&q_pos,&q_total) && q_total > 0)
			{
				index_total = q_total;
				string_printf(index_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_POSITION_FORMAT),q_pos,q_total);
			}
			else
			{
				nav_index = _viv_status_nav_index();
				if (nav_index > 0)
				{
					index_total = _viv_playlist_count;
					string_printf(index_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_POSITION_FORMAT),nav_index,_viv_playlist_count);
				}
			}
		}

		*preload_buf = 0;
		
		if ((_viv_slot_current.image_wide) && (_viv_slot_current.image_high))
		{
			string_format_number(widebuf,_viv_slot_current.image_wide);
			string_format_number(highbuf,_viv_slot_current.image_high);
		
			string_printf(dimension_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_DIMENSION_FORMAT),widebuf,highbuf);
		}
		else
		{
			string_copy_utf8_string(dimension_buf,(const utf8_t *)"");
		}

		if (*_viv_slot_current.fd.cFileName)
		{
			LARGE_INTEGER size;
			
			size.HighPart = _viv_slot_current.fd.nFileSizeHigh;
			size.LowPart = _viv_slot_current.fd.nFileSizeLow;
			
			if (size.QuadPart)
			{
				NUMBERFMT numberfmt;
				localization_id_t size_unit_id;
				
				if (*dimension_buf)
				{
					string_cat_utf8(dimension_buf," ");
				}
				
				string_cat_utf8(dimension_buf,"(");
				
				// adaptive size units: a 4 gb scan used to show as a row of comma
				// separated kilobytes. pick b / kb / mb / gb by magnitude, with
				// one decimal place above a kilobyte (integer math only). each
				// rung hands over before the lower unit's reading reaches four
				// digits: "1,024 kb" and "1,024.0 mb" read as the broken row
				// this ladder was written to end, and the next unit up rounds
				// the same boundary to "1.0" instead.
				if (size.QuadPart < 1024)
				{
					string_format_number(widebuf,size.QuadPart);

					size_unit_id = LOCALIZATION_ID_STATUS_BAR_SIZE_BYTES_FORMAT;
				}
				else
				if (size.QuadPart < (((LONGLONG)1024 * 1024) - 512))
				{
					// rounded half, like the mb/gb rungs below, not ceil: the
					// old (size + 1023) / 1024 showed "2 kb" for 1,025 bytes.
					string_format_number(widebuf,(size.QuadPart + 512) / 1024);

					size_unit_id = LOCALIZATION_ID_STATUS_BAR_SIZE_KB_FORMAT;
				}
				else
				{
					VIV_UINT64 divisor;
					VIV_UINT64 tenths;
					DWORD whole;
					DWORD frac;

					// start in mb; when a reading would print four digits, the
					// same rounded reading climbs one unit up (1,073,741,822
					// bytes: "1,024.0 mb" before, "1.0 gb" now; a terabyte
					// scan: "1.0 tb"). the ladder ends at tb - the ceiling a
					// petabyte-scale reading would round past.
					divisor = (VIV_UINT64)1024 * 1024;
					size_unit_id = LOCALIZATION_ID_STATUS_BAR_SIZE_MB_FORMAT;
					tenths = (((VIV_UINT64)size.QuadPart * 10) + (divisor / 2)) / divisor;
					if (tenths >= (10 * 1024))
					{
						divisor = (VIV_UINT64)1024 * 1024 * 1024;
						size_unit_id = LOCALIZATION_ID_STATUS_BAR_SIZE_GB_FORMAT;
						tenths = (((VIV_UINT64)size.QuadPart * 10) + (divisor / 2)) / divisor;
					}
					if (tenths >= (10 * 1024))
					{
						divisor = (VIV_UINT64)1024 * 1024 * 1024 * 1024;
						size_unit_id = LOCALIZATION_ID_STATUS_BAR_SIZE_TB_FORMAT;
						tenths = (((VIV_UINT64)size.QuadPart * 10) + (divisor / 2)) / divisor;
					}

					// one decimal place, rounded: (bytes * 10 + divisor / 2) / divisor
					whole = (DWORD)(tenths / 10);
					frac = (DWORD)(tenths % 10);
					
					string_format_number(widebuf,whole);
					string_cat_utf8(widebuf,(const utf8_t *)".");
					
					// the decimal tail writes two cells by hand (digit, terminator):
					// the length check keeps the pair inside the buffer instead of
					// leaning on the whole part's practical smallness.
					if (string_get_length(widebuf) < (STRING_SIZE - 2))
					{
						uintptr_t tail_len;

						// keep the length before overwriting the terminator.
						tail_len = string_get_length(widebuf);
						widebuf[tail_len] = (wchar_t)('0' + frac);
						widebuf[tail_len + 1] = 0;
					}
				}
				
				// the kb band ends half a kilobyte below the mb line now, and
				// its readings carry no decimal; everything the mb/gb rungs
				// print rides one decimal place.
				numberfmt.NumDigits = (size.QuadPart < (((LONGLONG)1024 * 1024) - 512)) ? 0 : 1;
				numberfmt.LeadingZero = 0;
				numberfmt.Grouping = 3;
				numberfmt.lpThousandSep = L",";
				numberfmt.lpDecimalSep = L".";
				numberfmt.NegativeOrder = 0;
				
				GetNumberFormat(LOCALE_USER_DEFAULT,0,widebuf,&numberfmt,highbuf,STRING_SIZE);
				
				string_cat(dimension_buf,highbuf);
				string_cat_utf8(dimension_buf,localization_get_string(size_unit_id));
				string_cat_utf8(dimension_buf,")");
			}
		}
		
		_viv_status_frame_text(frame_buf);
		
		// this is just noise..
		
		if ((_viv_load_is_preload) && (_viv_slot_preload.state == 0) && (!_viv_should_activate_preload_on_load) && (!_VIV_LOAD_TERMINATED()) && (!_viv_slot_preload.frame_loaded_count))
		{
			string_copy_utf8_string(preload_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_PRELOAD));
		}

		text = L"";

		if (_viv_status_temp_text)
		{
			text = _viv_status_temp_text;
		}
		else
		if ((_viv_load_image_thread) && ((!_viv_load_is_preload) || (_viv_should_activate_preload_on_load)))
		{
			string_copy_utf8_string(text_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_LOADING));
			text = text_buf;
		}
		else
		if (_viv_status_failure_line(text_buf))
		{
			// rc.17: the lifted line - the title bar borrows the same
			// chain when the strip is gone (see _viv_update_title).
			text = text_buf;
		}
		else
		if (_viv_is_slideshow)
		{
			string_copy_utf8_string(text_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_SLIDESHOW_PLAYING));
			text = text_buf;
		}
		else if (_viv_rotation_busy())
		{
			string_copy_utf8_string(text_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_ROTATING));
			text = text_buf;
		}
		else if (_viv_hw_render_fallback)
		{
			string_copy_utf8_string(text_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_RENDERER_FALLBACK));
			text = text_buf;
		}
		else if (_viv_rotation_active())
		{
			string_copy_utf8_string(text_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_ROTATED_PREVIEW));
			text = text_buf;
		}

		index_wide = 0;
		dimension_wide = 0;
		frame_wide = 0;
		preload_wide = 0;
		minwide = (72 * os_logical_wide) / 96;

		hdc = GetDC(_viv_status_hwnd);
		if (hdc)
		{
			HFONT hfont;
			
			hfont = _viv_ui_font(VIV_UI_FONT_NUMBER);
			if (hfont)
			{
				SIZE size;
				HGDIOBJ last_font;
				
				last_font = SelectObject(hdc,hfont);
				
				if (*index_buf)
				{
					wchar_t index_reserve[STRING_SIZE];
					const wchar_t *index_measure;
					// the slack over the exact fit: the draw rect insets VIV_UI_PAD
					// a side, so a pane sized to its extent alone gives the text
					// zero room. the width rides the draw's own layout now (see
					// _viv_status_text_wide): gettextextentpoint32 sat a few
					// pixels under it and the two-dip slack never covered the
					// gap ("1 / 3" painted as "1 ..." through rc.6, the slack
					// already in place). measure at the folder total ceiling so
					// switching 9 / 14 -> 10 / 14 keeps the pane edge steady.
					index_measure = index_buf;
					if (index_total > 0)
					{
						string_printf(index_reserve,localization_get_string(LOCALIZATION_ID_STATUS_BAR_POSITION_FORMAT),index_total,index_total);
						index_measure = index_reserve;
					}
					index_wide = _viv_status_text_wide(hdc,index_measure) + VIV_UI_SCALE(VIV_UI_PAD * 2 + VIV_UI_STATUS_SLACK + VIV_UI_STATUS_PANE_RESERVE,os_logical_wide,96);
				}

				{
					// the same draw-side measure, and it matters most when the
					// window is maximized: the grip reservation below is skipped
					// there, so this pane rides the exact fit alone - the
					// resolution and the size readout ellipsized on maximized
					// windows.
					dimension_wide = _viv_status_text_wide(hdc,dimension_buf) + VIV_UI_SCALE(VIV_UI_PAD * 2 + VIV_UI_STATUS_SLACK + VIV_UI_STATUS_PANE_RESERVE,os_logical_wide,96);

					if (dimension_wide < minwide)
					{
						dimension_wide = minwide;
					}
				}

				if (*frame_buf)
				{
					wchar_t reserve_buf[STRING_SIZE];
					
					// the ceiling, not the opening text: the counter grows as
					// the animation plays (1..count), so measuring "1 / count"
					// let the 9-to-10 boundary fall back to this full rebuild
					// mid-play - once per gif, on the first lap, the field
					// report's hitch. the widest text the mode can show is
					// "count / count" (the minus prefix included); the pane is
					// born at that width and never grows - the fast path's
					// fallback below stays as the font-change net.
					_viv_status_frame_text_at(reserve_buf,_viv_slot_current.frame_count);
					
					{
						// the born width carries the pane tolerance too, on the
						// same draw-side measure: a long counter rides the exact
						// fit otherwise, and the ellipsis fires on the counter's
						// own text.
						frame_wide = _viv_status_text_wide(hdc,reserve_buf) + VIV_UI_SCALE(VIV_UI_PAD * 2 + VIV_UI_STATUS_SLACK + VIV_UI_STATUS_PANE_RESERVE,os_logical_wide,96);

						if (frame_wide < minwide)
						{
							frame_wide = minwide;
						}
					}
				}

				SelectObject(hdc,_viv_ui_font(VIV_UI_FONT_STATUS));
				if (*text && GetTextExtentPoint32W(hdc,text,(int)string_get_length(text),&size))
					message_wide = size.cx + VIV_UI_SCALE(VIV_UI_PAD * 2,os_logical_wide,96);
				if (*preload_buf)
				{
					if (GetTextExtentPoint32(hdc,preload_buf,string_get_length(preload_buf),&size))
					{
						preload_wide = size.cx + VIV_UI_SCALE(VIV_UI_PAD * 2,os_logical_wide,96);
					}
				}

				/* filename pane width is allocated proportionally below so the
				 * adjacent xx / xx index pane stays anchored across image changes. */

				SelectObject(hdc,last_font);
			}
			
			ReleaseDC(_viv_status_hwnd,hdc);
		}
		
		if (!_viv_is_fullscreen && !IsZoomed(_viv_hwnd))
			dimension_wide += os_GetSystemMetricsForDpi(SM_CXVSCROLL,os_logical_wide) + borders[0];

		if (*filename)
		{
			int avail_wide;
			int slot_wide;
			int max_file;
			avail_wide = rect.right - rect.left;
			if (avail_wide < 0) avail_wide = 0;
			min_file = _viv_status_info_width() + VIV_UI_SCALE(44,os_logical_wide,96);
			slot_wide = avail_wide / 3;
			max_file = avail_wide - index_wide - preload_wide - message_wide - frame_wide - dimension_wide;
			if (slot_wide > max_file) slot_wide = max_file;
			if (slot_wide < min_file) slot_wide = min_file;
			if (slot_wide > avail_wide) slot_wide = avail_wide;
			file_wide = slot_wide;
		}
		
		widths[_VIV_STATUS_FILE] = file_wide;
		widths[_VIV_STATUS_INDEX] = index_wide;
		widths[_VIV_STATUS_PRELOAD] = preload_wide;
		widths[_VIV_STATUS_MESSAGE] = message_wide;
		widths[_VIV_STATUS_FRAME] = frame_wide;
		widths[_VIV_STATUS_DIMENSION] = dimension_wide;

		part_count = _viv_status_layout_parts(widths,rect.right - rect.left,
			_viv_status_info_width() + VIV_UI_SCALE(44,os_logical_wide,96),part_array,_viv_status_roles);
		_viv_status_frame_pane = _viv_status_file_pane = _viv_status_index_pane = -1;
		_viv_status_frame_wide = widths[_VIV_STATUS_FRAME];

		for (parti=0; parti<part_count; parti++)
		{
			if (_viv_status_roles[parti] == _VIV_STATUS_FILE)
				_viv_status_file_pane = parti;
			if (_viv_status_roles[parti] == _VIV_STATUS_INDEX)
				_viv_status_index_pane = parti;
			if (_viv_status_roles[parti] == _VIV_STATUS_FRAME)
			{
				_viv_status_frame_pane = parti;
			}
		}

		SendMessage(_viv_status_hwnd,SB_SETPARTS,part_count,(LPARAM)part_array);

		texts[_VIV_STATUS_FILE] = filename;
		texts[_VIV_STATUS_INDEX] = index_buf;
		texts[_VIV_STATUS_PRELOAD] = preload_buf;
		texts[_VIV_STATUS_MESSAGE] = text;
		texts[_VIV_STATUS_FRAME] = frame_buf;
		texts[_VIV_STATUS_DIMENSION] = dimension_buf;

		for (parti=0; (parti<part_count) && (parti<_VIV_STATUS_PART_MAX); parti++)
		{
			_viv_status_set(parti,texts[_viv_status_roles[parti]]);
		}
		_viv_status_tooltip_sync();

		_viv_zoom_edit_layout();
		InvalidateRect(_viv_status_hwnd,0,FALSE);
	}
	else
	{
		// rc.17: no status bar - the failure line rides the title bar
		// instead (every load settles through here, so the borrow
		// follows the same beats the panes do).
		_viv_update_title();
	}
}
static void _viv_status_set(int part,const wchar_t *text)
{
	static HWND part_text_hwnd;
	static BYTE part_live[_VIV_STATUS_PART_MAX];
	
	if ((part < 0) || (part >= _VIV_STATUS_PART_MAX))
	{
		return;
	}
	
	// the store must match the live control: a recreated status bar (or a
	// hidden one: updates keep flowing) starts with empty panes, so the
	// store flushes whenever the window identity changes - otherwise an
	// unchanged text would skip its SB_SETTEXTW and leave the pane blank.
	if (part_text_hwnd != _viv_status_hwnd)
	{
		part_text_hwnd = _viv_status_hwnd;
		
		os_zero_memory(_viv_status_part_text,sizeof(_viv_status_part_text));
		os_zero_memory(part_live,sizeof(part_live));
	}
	
	// a pane the control was never told about never draws: the empty-bar
	// case showed the light comctl face because no WM_DRAWITEM fired at
	// all (the bottom white bar). send once per pane per bar so the owner
	// draw fill owns the strip even when every text is empty.
	if ((string_compare(_viv_status_part_text[part],text) != 0) || (!part_live[part]))
	{
		// SBT_OWNERDRAW: the pane text lives in our store; the draw
		// reads the pane index from itemID (the official carrier),
		// with this lparam as the itemData fallback.
		string_copy(_viv_status_part_text[part],text);
		
		SendMessage(_viv_status_hwnd,SB_SETTEXTW,(WPARAM)(part | SBT_OWNERDRAW | SBT_NOBORDERS),(LPARAM)part);
		
		part_live[part] = 1;
	}
}
// Keep the suffix of a long filename visible when its extension fits.
static const wchar_t *_viv_status_elide_filename(HDC hdc,const wchar_t *name,int width,wchar_t *label)
{
	const wchar_t *extension = wcsrchr(name,L'.');
	int length = (int)string_get_length(name);
	int prefix = 0;
	SIZE size;

	if (!extension || extension == name || width <= 0 ||
		!GetTextExtentPoint32W(hdc,name,length,&size) || size.cx <= width) return name;
	label[0] = L'\x2026';
	string_copy(label+1,extension);
	if (!GetTextExtentPoint32W(hdc,label,length-(int)(extension-name)+1,&size) || size.cx >= width ||
		!GetTextExtentExPointW(hdc,name,(int)(extension-name),width-size.cx,&prefix,NULL,&size)) return name;

	// Win32 measures UTF-16 code units. Keep a surrogate pair together.
	if (prefix > 0 && name[prefix-1] >= 0xd800 && name[prefix-1] <= 0xdbff) prefix--;
	if (prefix >= extension - name) return name;
	os_copy_memory(label,name,(SIZE_T)prefix*sizeof(*label));
	label[prefix] = L'\x2026';
	string_copy(label+prefix+1,extension);
	return label;
}

// the draw trace's gate and cap: the env arms the instrument and the first
// 256 owner draws carry it (a strip redraws constantly; the question needs
// one settled frame, not a log farm). seq 0 answers "write nothing".
static int _viv_status_draw_trace_next(void)
{
	static int armed = -1;
	static int drawn = 0;
	char env_trace[8];

	if (armed < 0)
	{
		armed = (GetEnvironmentVariableA("VIV_STATUS_DRAW_TRACE",env_trace,sizeof(env_trace)) > 0 && env_trace[0] != '0') ? 1 : 0;
	}
	if (!armed) return 0;
	if (drawn < 256) drawn++;
	return (drawn <= 256) ? drawn : 0;
}

// owner draw one status pane: the dark palette for the dark ui, a
// faithful light replica otherwise. the texts come from the pane store;
// an overlong text (a capped resolution pane) ellipsizes instead of
// bleeding into the next pane.
int _viv_status_draw_item(DRAWITEMSTRUCT *draw_item)
{
	HDC hdc;
	RECT text_rect;
	HFONT hfont;
	HGDIOBJ last_font;
	COLORREF text_color;
	int part;
	const wchar_t *text;
	wchar_t label[STRING_SIZE];
	
	if (!draw_item)
	{
		return 0;
	}
	
	hdc = draw_item->hDC;
	
	if (!hdc)
	{
		return 0;
	}
	
	// comctl carries the pane index in itemID - the official carrier
	// for status bar draws. the itemData holds whatever lparam the
	// pane's SB_SETTEXTW stored (ours: the same index), so it stays the
	// compatibility fallback for a draw that did not come from our own
	// send.
	part = (int)draw_item->itemID;
	
	if ((part < 0) || (part >= _VIV_STATUS_PART_MAX))
	{
		part = (int)draw_item->itemData;
	}
	
	if ((part < 0) || (part >= _VIV_STATUS_PART_MAX))
	{
		// an unresolvable pane still owns its pixels: paint the strip
		// face so a mystery draw reads as a quiet pane instead of the
		// light comctl slab (the rc.11 bottom white bar was exactly a
		// draw nobody answered).
		FillRect(hdc,&draw_item->rcItem,viv_theme_brush(VIV_TK_CHROME));
		
		return 1;
	}
	
	// the strip face matches its erase and grip in both themes.
	FillRect(hdc,&draw_item->rcItem,viv_theme_brush(VIV_TK_CHROME));
	
	text_color = viv_theme_color(VIV_TK_TEXT);
	
	// draw the text inset like the native panes.
	text_rect = draw_item->rcItem;
	text_rect.left += VIV_UI_SCALE(VIV_UI_PAD,os_logical_wide,96);
	text_rect.right -= VIV_UI_SCALE(VIV_UI_PAD,os_logical_wide,96);
	
	text = _viv_status_part_text[part];
	if (_viv_status_roles[part] == _VIV_STATUS_FILE)
		hfont = _viv_ui_font(VIV_UI_FONT_STATUS);
	else if (_viv_status_roles[part] == _VIV_STATUS_MESSAGE || _viv_status_roles[part] == _VIV_STATUS_PRELOAD)
		hfont = _viv_ui_font(VIV_UI_FONT_STATUS);
	else
		hfont = _viv_ui_font(VIV_UI_FONT_NUMBER);
	last_font = 0;
	
	if (hfont)
	{
		last_font = SelectObject(hdc,hfont);
	}
	
	SetBkMode(hdc,TRANSPARENT);
	SetTextColor(hdc,text_color);
	
	if (_viv_status_roles[part] == _VIV_STATUS_FILE)
	{
		RECT zones[_VIV_STATUS_TOOL_COUNT];
		int glyph_size = VIV_UI_SCALE(16,os_logical_high,96);
		HICON icon = glyphs_icon(GLYPH_INFO,_viv_is_dark(),glyph_size);
		_viv_status_file_rects(zones);
		if (icon && zones[_VIV_STATUS_INFO_TOOL].right - zones[_VIV_STATUS_INFO_TOOL].left >= glyph_size)
		{
			RECT *info = &zones[_VIV_STATUS_INFO_TOOL];
			DrawIconEx(hdc,info->left + (info->right - info->left - glyph_size) / 2,
				info->top + (info->bottom - info->top - glyph_size) / 2,
				icon,glyph_size,glyph_size,0,NULL,DI_NORMAL);
		}
		text_rect.left = zones[_VIV_STATUS_LINK_TOOL].left + VIV_UI_SCALE(VIV_UI_PAD,os_logical_wide,96);
		if (IsRectEmpty(&zones[_VIV_STATUS_LINK_TOOL])) text_rect.left = text_rect.right;
		text = _viv_status_elide_filename(hdc,text,text_rect.right - text_rect.left,label);
		SetTextColor(hdc,viv_theme_color(VIV_TK_TEXT));
	}
	if (text_rect.right > text_rect.left)
	{
		_viv_ui_text_rect(hdc,&text_rect);
		DrawTextW(hdc,text,-1,&text_rect,DT_LEFT|DT_TOP|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
	}

	// the draw trace (VIV_STATUS_DRAW_TRACE=1): the first 256 owner draws
	// append pane, role, the rect, both engines' width in that dc and the
	// font metrics to %TEMP%\viv_status_trace.log - where does the width go.
	{
		int trace_seq = _viv_status_draw_trace_next();

		if (trace_seq)
		{
			wchar_t trace_directory[MAX_PATH],trace_path[MAX_PATH],trace_line[512],trace_text[41];
			DWORD trace_length,trace_written;
			SIZE trace_size;
			RECT trace_calc;
			TEXTMETRICW trace_metric;
			HANDLE trace_file;
			int trace_extent = -1,trace_natural = -1,trace_height = -1,trace_ave = -1;
			int trace_chars = string_get_length(text);

			if (trace_chars > 40) trace_chars = 40;
			os_copy_memory(trace_text,text,trace_chars * sizeof(wchar_t));
			trace_text[trace_chars] = 0;
			trace_length = GetTempPathW(MAX_PATH,trace_directory);
			if (trace_length && trace_length < MAX_PATH - 32)
			{
				wsprintfW(trace_path,L"%sviv_status_trace.log",trace_directory);
				if (GetTextExtentPoint32W(hdc,text,string_get_length(text),&trace_size)) trace_extent = trace_size.cx;
				trace_calc.left = trace_calc.top = 0;
				trace_calc.right = trace_calc.bottom = 32767;
				DrawTextW(hdc,text,-1,&trace_calc,DT_LEFT|DT_TOP|DT_SINGLELINE|DT_NOPREFIX|DT_CALCRECT);
				trace_natural = trace_calc.right - trace_calc.left;
				if (GetTextMetricsW(hdc,&trace_metric))
				{
					trace_height = trace_metric.tmHeight;
					trace_ave = trace_metric.tmAveCharWidth;
				}
				wsprintfW(trace_line,L"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s\r\n",
					trace_seq,part,_viv_status_roles[part],
					draw_item->rcItem.left,draw_item->rcItem.right,
					text_rect.right - text_rect.left,trace_extent,trace_natural,
					trace_height,trace_ave,trace_text);
				trace_file = CreateFileW(trace_path,FILE_APPEND_DATA,FILE_SHARE_READ,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
				if (trace_file != INVALID_HANDLE_VALUE)
				{
					WriteFile(trace_file,trace_line,(DWORD)(lstrlenW(trace_line) * sizeof(wchar_t)),&trace_written,NULL);
					CloseHandle(trace_file);
				}
			}
		}
	}

	if (last_font)
	{
		SelectObject(hdc,last_font);
	}
	
	return 1;
}
int _viv_get_status_high(void)
{
	if (_viv_status_hwnd)
	{
		RECT rect;
		
		GetWindowRect(_viv_status_hwnd,&rect);
		
		return rect.bottom - rect.top;
	}
	
	return 0;
}
// the top chrome stack: the menubar plus the toolbar strip, both client
// side children that own the top of the client area. the image viewport
// starts below them (and above the status bar); the helpers return 0 for
// hidden strips, so fullscreen collapses this to the plain client top.
int _viv_get_view_top(void)
{
	int menubar;
	int commands;

	// the one band: the menus and the command cluster are siblings at
	// the same y, so the top chrome counts the strip once - the band is
	// the taller of the two (both ride 48 dip).
	menubar = _viv_menubar_high();
	commands = _viv_get_controls_high();

	return (commands > menubar) ? commands : menubar;
}

int _viv_get_controls_high(void)
{
	// the window fit math only wants the strip height; the strip owns
	// the touch scaling now.
	return _viv_toolbar_high();
}
static LRESULT CALLBACK _viv_fullscreen_proc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
	switch(msg)
	{
		case WM_PAINT:
		{
			RECT rect;
			PAINTSTRUCT ps;
			
			GetClientRect(hwnd,&rect);
			BeginPaint(hwnd,&ps);
			EndPaint(hwnd,&ps);
			break;
		}
			
		case WM_ERASEBKGND:
			return 1;
	}
	
	return DefWindowProc(hwnd,msg,wParam,lParam);
}
void _viv_status_set_temp_text(wchar_t *text)
{
	if (_viv_status_temp_text)
	{
		KillTimer(_viv_hwnd,VIV_ID_STATUS_TEMP_TEXT_TIMER);
		
		mem_free(_viv_status_temp_text);
		
		_viv_status_temp_text = 0;
	}
	
	if (text)
	{
		_viv_status_temp_text = string_alloc(text);
	}
	
	_viv_status_update();
	
	if (_viv_status_temp_text)
	{
		SetTimer(_viv_hwnd,VIV_ID_STATUS_TEMP_TEXT_TIMER,3000,0);
	}
}
void _viv_status_update_temp_pos_zoom(void)
{
	// the zoom percent now lives in its own always visible status bar pane,
	// so the old three second temporary text flash is gone: a plain status
	// refresh repaints the pane.
	_viv_status_update();
}
void _viv_status_update_slideshow_rate(void)
{
	wchar_t wbuf[STRING_SIZE];
	const utf8_t *res;
	int r;
	
	if ((config_slideshow_rate / 60000) && ((config_slideshow_rate % 60000) == 0))
	{
		r = config_slideshow_rate / 60000;
		res = localization_get_string(LOCALIZATION_ID_STATUS_BAR_MINUTES);
	}
	else
	if ((config_slideshow_rate / 1000) && ((config_slideshow_rate % 1000) == 0))
	{
		r = config_slideshow_rate / 1000;
		res = localization_get_string(LOCALIZATION_ID_STATUS_BAR_SECONDS);
	}
	else
	{
		r = config_slideshow_rate;
		res = localization_get_string(LOCALIZATION_ID_STATUS_BAR_MILLISECONDS);
	}
	
	string_printf(wbuf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_SLIDESHOW_RATE_FORMAT),r,res);
	
	_viv_status_set_temp_text(wbuf);
}
void _viv_zoomui_update(void)
{
	if (!zoomui_is_created())
	{
		zoomui_init(_viv_hwnd);

		// layout the new zoom controls.
		_viv_on_size();
	}

	// one seven cell row serves both modes (the zoomui header owns the
	// story): the fullscreen copy auto hides when idle, the windowed
	// copy stays.
	zoomui_set_fullscreen(_viv_is_fullscreen);

	zoomui_show(config_show_zoom_controls || _viv_is_fullscreen);
}
void _viv_show_cursor(void)
{
	if (_viv_is_hide_cursor_timer)
	{
		KillTimer(_viv_hwnd,VIV_ID_HIDE_CURSOR_TIMER);
	
		_viv_is_hide_cursor_timer = 0;
	}

	if (!_viv_is_cursor_shown)
	{
		ShowCursor(TRUE);
		
		_viv_is_cursor_shown = 1;
	}
}
void _viv_hide_cursor(void)
{
	if (_viv_is_hide_cursor_timer)
	{
		KillTimer(_viv_hwnd,VIV_ID_HIDE_CURSOR_TIMER);
	
		_viv_is_hide_cursor_timer = 0;
	}

	if (_viv_is_cursor_shown)
	{
		ShowCursor(FALSE);
		
		_viv_is_cursor_shown = 0;
	}
}
int _viv_should_show_cursor(void)
{
	if (!_viv_in_popup_menu)
	{
		if ((*_viv_slot_current.fd.cFileName) && (!_viv_file_not_found) && (!_viv_load_failed))
		{
			if (GetForegroundWindow() == _viv_hwnd)
			{
				if (_viv_is_mouseover)
				{
					if (!GetCapture())
					{
						if ((_viv_is_fullscreen) || (config_windowed_hide_cursor))
						{
							{
								return 0;
							}
						}
					}
				}
			}
		}
	}
			
	return 1;
}
void _viv_update_show_cursor(void)
{
	if (_viv_should_show_cursor())
	{
		_viv_show_cursor();
	}
	else
	{
		_viv_start_hide_cursor_timer();
	}
}
void _viv_start_hide_cursor_timer(void)
{
	if (!_viv_is_hide_cursor_timer)
	{
		SetTimer(_viv_hwnd,VIV_ID_HIDE_CURSOR_TIMER,_VIV_HIDE_CURSOR_DELAY,0);
		
		_viv_is_hide_cursor_timer = 1;
	}
}
// ---- the pixel chip ----

// the hover facts' one home: a click-through chip that follows the cursor
// over the canvas. a permanent pane was the wrong shape for a fact that
// only exists while the pointer does - the strip kept the wide tail the
// pair forced onto every window for one hover at a time. the settings
// row still owns whether the chip appears (the ini key never moved).
static HWND _viv_pixel_chip_hwnd = 0;
static BYTE _viv_pixel_chip_tracking = 0;

#define _VIV_PIXEL_CHIP_LINE 20 // one readout line's dip height.

static LRESULT CALLBACK _viv_pixel_chip_proc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
	switch(msg)
	{
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			RECT rect;
			RECT line_rect;
			HDC hdc;
			HFONT font;
			HGDIOBJ old_font;
			wchar_t pos_buf[STRING_SIZE];
			wchar_t rgb_buf[STRING_SIZE];
			int pad;
			int line_high;

			hdc = BeginPaint(hwnd,&ps);

			GetClientRect(hwnd,&rect);
			{
				int radius = VIV_UI_SCALE(VIV_UI_RADIUS,os_logical_wide,96);
				HPEN pen = CreatePen(PS_SOLID,1,viv_theme_color(VIV_TK_LINE));
				HPEN old_pen = (HPEN)SelectObject(hdc,pen);
				HGDIOBJ old_brush = SelectObject(hdc,viv_theme_brush(VIV_TK_FACE));
				if ((radius < 2) || ((rect.right - rect.left) < radius * 4) || ((rect.bottom - rect.top) < radius * 4))
				{
					radius = 2;
				}
				FillRect(hdc,&rect,viv_theme_brush(VIV_TK_FACE));
				RoundRect(hdc,rect.left,rect.top,rect.right,rect.bottom,radius * 2,radius * 2);
				SelectObject(hdc,old_brush);
				SelectObject(hdc,old_pen);
				DeleteObject(pen);
			}

			pad = VIV_UI_SCALE(VIV_UI_PAD,os_logical_wide,96);
			line_high = (rect.bottom - rect.top - pad * 2) / 2;

			string_printf(pos_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_PIXEL_POS_FORMAT),_viv_src_pixel_x,_viv_src_pixel_y);
			string_printf(rgb_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_RGB_FORMAT),_viv_src_pixel_r,_viv_src_pixel_g,_viv_src_pixel_b);

			font = _viv_ui_font(VIV_UI_FONT_NUMBER);
			old_font = 0;

			if (font)
			{
				old_font = SelectObject(hdc,font);
			}

			SetBkMode(hdc,TRANSPARENT);
			SetTextColor(hdc,viv_theme_color(VIV_TK_TEXT));

			line_rect.left = rect.left + pad;
			line_rect.top = rect.top + pad;
			line_rect.right = rect.right - pad;
			line_rect.bottom = line_rect.top + line_high;
			DrawTextW(hdc,pos_buf,-1,&line_rect,DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS);

			line_rect.top = line_rect.bottom;
			line_rect.bottom = rect.bottom - pad;
			DrawTextW(hdc,rgb_buf,-1,&line_rect,DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS);

			if (old_font)
			{
				SelectObject(hdc,old_font);
			}

			EndPaint(hwnd,&ps);

			return 0;
		}

		case WM_ERASEBKGND:
			return 1;

		case WM_MOUSEACTIVATE:

			// the chip is a readout, never a target: the click beneath it
			// belongs to the canvas (the transparent style already passes the
			// mouse through - this keeps the focus story honest too).
			return MA_NOACTIVATE;
	}

	return DefWindowProc(hwnd,msg,wParam,lParam);
}

static void _viv_pixel_chip_create(void)
{
	if (_viv_pixel_chip_hwnd)
	{
		return;
	}

	// no class brush: the paint owns the face, and an erase that bypassed
	// it must not flash white (the 1.1.03 lesson, again).
	os_RegisterClassEx(
		0,
		_viv_pixel_chip_proc,
		0,
		LoadCursor(NULL,IDC_ARROW),
		NULL,
		"_VIV_PIXEL_CHIP",
		0);

	_viv_pixel_chip_hwnd = os_CreateWindowEx(
		WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
		"_VIV_PIXEL_CHIP",
		"",
		WS_POPUP,
		0,0,0,0,
		_viv_hwnd,0,os_hinstance,NULL);
}

void _viv_pixel_chip_follow(void)
{
	POINT pt;
	HDC hdc;
	HFONT font;
	HGDIOBJ old_font;
	SIZE size;
	wchar_t pos_buf[STRING_SIZE];
	wchar_t rgb_buf[STRING_SIZE];
	int wide;
	int high;
	int pad;
	int line_high;
	int radius;
	HRGN rgn;

	if (!config_pixel_info)
	{
		return;
	}

	_viv_pixel_chip_create();

	if (!_viv_pixel_chip_hwnd)
	{
		return;
	}

	string_printf(pos_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_PIXEL_POS_FORMAT),_viv_src_pixel_x,_viv_src_pixel_y);
	string_printf(rgb_buf,localization_get_string(LOCALIZATION_ID_STATUS_BAR_RGB_FORMAT),_viv_src_pixel_r,_viv_src_pixel_g,_viv_src_pixel_b);

	pad = VIV_UI_SCALE(VIV_UI_PAD,os_logical_wide,96);
	line_high = VIV_UI_SCALE(_VIV_PIXEL_CHIP_LINE,os_logical_high,96);
	high = pad * 2 + line_high * 2;

	wide = 0;

	hdc = GetDC(_viv_pixel_chip_hwnd);

	if (hdc)
	{
		font = _viv_ui_font(VIV_UI_FONT_NUMBER);
		old_font = 0;

		if (font)
		{
			old_font = SelectObject(hdc,font);
		}

		if (GetTextExtentPoint32(hdc,pos_buf,string_get_length(pos_buf),&size) && (size.cx > wide))
		{
			wide = size.cx;
		}

		if (GetTextExtentPoint32(hdc,rgb_buf,string_get_length(rgb_buf),&size) && (size.cx > wide))
		{
			wide = size.cx;
		}

		if (old_font)
		{
			SelectObject(hdc,old_font);
		}

		ReleaseDC(_viv_pixel_chip_hwnd,hdc);
	}

	wide += pad * 2;

	// the rounded shape rides the shared radius token, cut fresh at every
	// size (the region is the system's once set - never freed here).
	radius = VIV_UI_SCALE(VIV_UI_RADIUS,os_logical_wide,96);

	if ((radius < 2) || (wide < radius * 4) || (high < radius * 4))
	{
		radius = 2;
	}

	rgn = CreateRoundRectRgn(0,0,wide + 1,high + 1,radius * 2,radius * 2);

	if (rgn)
	{
		SetWindowRgn(_viv_pixel_chip_hwnd,rgn,FALSE);
	}

	GetCursorPos(&pt);

	{
		int chip_x = pt.x + pad;
		int chip_y = pt.y + pad;
		HMONITOR monitor = MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
		if (monitor)
		{
			MONITORINFO mi;
			mi.cbSize = sizeof(mi);
			if (GetMonitorInfoW(monitor,&mi))
			{
				if (chip_x + wide > mi.rcWork.right) chip_x = pt.x - pad - wide;
				if (chip_y + high > mi.rcWork.bottom) chip_y = pt.y - pad - high;
				if (chip_x < mi.rcWork.left) chip_x = mi.rcWork.left;
				if (chip_y < mi.rcWork.top) chip_y = mi.rcWork.top;
			}
		}
		// the chip rides past the cursor's lower right, one pad clear of it -
		// close enough to read as the pixel's own label, clear enough to keep
		// the read beneath it visible.
		SetWindowPos(_viv_pixel_chip_hwnd,HWND_TOPMOST,chip_x,chip_y,wide,high,SWP_NOACTIVATE | SWP_SHOWWINDOW);
	}

	InvalidateRect(_viv_pixel_chip_hwnd,0,FALSE);
	_viv_pixel_chip_tracking = 1;
}

void _viv_pixel_chip_hide(void)
{
	if ((_viv_pixel_chip_hwnd) && (_viv_pixel_chip_tracking))
	{
		_viv_pixel_chip_tracking = 0;

		ShowWindow(_viv_pixel_chip_hwnd,SW_HIDE);
	}
}
