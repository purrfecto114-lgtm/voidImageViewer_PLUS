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
// viv_queue.c - popup image queue list anchored to the status bar xx/xx badge.
#include "viv.h"
#include "viv_state.h"
#include "viv_queue.h"
#include "viv_playlist.h"
#include "viv_load.h"
#include "viv_theme.h"

#define _VIV_QUEUE_CLASS_NAME        L"voidImageViewer_QueuePopup"
#define _VIV_QUEUE_MAX_ITEMS         10000
#define _VIV_QUEUE_HEADER_HIGH       92
#define _VIV_QUEUE_ROW_HIGH          38
#define _VIV_QUEUE_PAD_X             14
#define _VIV_QUEUE_CLOSE_SIZE        24
#define _VIV_QUEUE_SCROLLBAR_WIDE    6
#define _VIV_QUEUE_PROGRESS_HIGH     4
#define _VIV_QUEUE_ANCHOR_GAP        6

#define _VIV_QUEUE_HIT_NONE          0
#define _VIV_QUEUE_HIT_CLOSE         1
#define _VIV_QUEUE_HIT_FILTER        2
#define _VIV_QUEUE_HIT_SORT          3
#define _VIV_QUEUE_HIT_SCROLLBAR     4

typedef struct _viv_queue_entry_s
{
	WIN32_FIND_DATA fd;
	BYTE viewed;
}_viv_queue_entry_t;

static HWND _viv_queue_hwnd = 0;
static ATOM _viv_queue_class = 0;
static int _viv_queue_visible = 0;
static _viv_queue_entry_t *_viv_queue_items = 0;
static int _viv_queue_count = 0;
static int _viv_queue_alloc = 0;
static int *_viv_queue_view_indices = 0;
static int _viv_queue_view_count = 0;
static int _viv_queue_view_alloc = 0;
static int _viv_queue_filter_unviewed = 0;
static int _viv_queue_current_index = -1;
static int _viv_queue_current_view_index = -1;
static int _viv_queue_viewed_count = 0;
static int _viv_queue_scroll_y = 0;
static int _viv_queue_touch_last_y = 0;
static BYTE _viv_queue_touch_have = 0;
static BYTE _viv_queue_drag_active = 0;
static BYTE _viv_queue_drag_moved = 0;
static int _viv_queue_drag_start_y = 0;
static int _viv_queue_drag_last_y = 0;
static BYTE _viv_queue_sb_drag = 0;
static int _viv_queue_sb_grab_offset = 0;
static int _viv_queue_hover_index = -1;
static int _viv_queue_hover_ctl = _VIV_QUEUE_HIT_NONE;
static int _viv_queue_tracking_mouse = 0;
static int _viv_queue_list_dirty = 1;
static int _viv_queue_from_playlist = 0;
static int _viv_queue_last_playlist_count = -1;
static int _viv_queue_last_sort = -1;
static int _viv_queue_last_sort_asc = -1;
static wchar_t _viv_queue_dir[STRING_SIZE];
static wchar_t _viv_queue_last_file[STRING_SIZE];
static HFONT _viv_queue_font_title = 0;
static HFONT _viv_queue_font_body = 0;
static HFONT _viv_queue_font_small = 0;
static HFONT _viv_queue_font_bold = 0;
static int _viv_queue_font_dpi = 0;

static int _viv_queue_scale(int px)
{
	return VIV_UI_SCALE(px,os_logical_high,96);
}

static int _viv_queue_is_zh(void)
{
	const utf8_t *s = localization_get_string(LOCALIZATION_ID_IMAGE_QUEUE);
	return (s && s[0] >= 0x80) ? 1 : 0;
}

static void _viv_queue_free_items(void)
{
	if (_viv_queue_items)
	{
		mem_free(_viv_queue_items);
		_viv_queue_items = 0;
	}
	if (_viv_queue_view_indices)
	{
		mem_free(_viv_queue_view_indices);
		_viv_queue_view_indices = 0;
	}
	_viv_queue_count = 0;
	_viv_queue_alloc = 0;
	_viv_queue_view_count = 0;
	_viv_queue_view_alloc = 0;
	_viv_queue_current_index = -1;
	_viv_queue_current_view_index = -1;
	_viv_queue_viewed_count = 0;
}

static void _viv_queue_ensure_fonts(void)
{
	int dpi = os_logical_high ? os_logical_high : 96;
	LOGFONTW lf;

	if (_viv_queue_font_dpi == dpi && _viv_queue_font_body)
	{
		return;
	}

	if (_viv_queue_font_title) { DeleteObject(_viv_queue_font_title); _viv_queue_font_title = 0; }
	if (_viv_queue_font_body)  { DeleteObject(_viv_queue_font_body);  _viv_queue_font_body = 0; }
	if (_viv_queue_font_small) { DeleteObject(_viv_queue_font_small); _viv_queue_font_small = 0; }
	if (_viv_queue_font_bold)  { DeleteObject(_viv_queue_font_bold);  _viv_queue_font_bold = 0; }

	os_zero_memory(&lf,sizeof(lf));
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = CLEARTYPE_QUALITY;
	string_copy_utf8_string(lf.lfFaceName,(const utf8_t *)"Segoe UI");

	lf.lfHeight = -MulDiv(10,dpi,72);
	lf.lfWeight = FW_SEMIBOLD;
	_viv_queue_font_title = CreateFontIndirectW(&lf);

	lf.lfHeight = -MulDiv(9,dpi,72);
	lf.lfWeight = FW_NORMAL;
	_viv_queue_font_body = CreateFontIndirectW(&lf);

	lf.lfHeight = -MulDiv(9,dpi,72);
	lf.lfWeight = FW_SEMIBOLD;
	_viv_queue_font_bold = CreateFontIndirectW(&lf);

	lf.lfHeight = -MulDiv(8,dpi,72);
	lf.lfWeight = FW_NORMAL;
	_viv_queue_font_small = CreateFontIndirectW(&lf);

	_viv_queue_font_dpi = dpi;
}

static int _viv_queue_entry_compare(const void *va,const void *vb)
{
	const _viv_queue_entry_t *a = (const _viv_queue_entry_t *)va;
	const _viv_queue_entry_t *b = (const _viv_queue_entry_t *)vb;
	return _viv_fd_compare(&a->fd,&b->fd);
}

static int _viv_queue_push_fd(const WIN32_FIND_DATA *fd)
{
	if (_viv_queue_count >= _VIV_QUEUE_MAX_ITEMS)
	{
		return 0;
	}
	if (_viv_queue_count >= _viv_queue_alloc)
	{
		int new_alloc = _viv_queue_alloc ? (_viv_queue_alloc * 2) : 64;
		_viv_queue_entry_t *next_buf;
		if (new_alloc > _VIV_QUEUE_MAX_ITEMS)
		{
			new_alloc = _VIV_QUEUE_MAX_ITEMS;
		}
		next_buf = (_viv_queue_entry_t *)mem_alloc(sizeof(_viv_queue_entry_t) * (SIZE_T)new_alloc);
		if (!next_buf)
		{
			return 0;
		}
		if (_viv_queue_items && _viv_queue_count > 0)
		{
			os_copy_memory(next_buf,_viv_queue_items,sizeof(_viv_queue_entry_t) * (SIZE_T)_viv_queue_count);
		}
		if (_viv_queue_items)
		{
			mem_free(_viv_queue_items);
		}
		_viv_queue_items = next_buf;
		_viv_queue_alloc = new_alloc;
	}
	os_copy_memory(&_viv_queue_items[_viv_queue_count].fd,fd,sizeof(WIN32_FIND_DATA));
	_viv_queue_items[_viv_queue_count].viewed = 0;
	_viv_queue_count++;
	return 1;
}

static void _viv_queue_copy_viewed(_viv_queue_entry_t *old_items,int old_count)
{
	int i;
	int j;

	if (!old_items || old_count <= 0)
	{
		return;
	}

	for(i=0;i<_viv_queue_count;i++)
	{
		for(j=0;j<old_count;j++)
		{
			if (old_items[j].viewed &&
				string_compare(_viv_queue_items[i].fd.cFileName,old_items[j].fd.cFileName) == 0)
			{
				_viv_queue_items[i].viewed = 1;
				break;
			}
		}
	}
}

static void _viv_queue_recount_viewed(void)
{
	int i;
	int count = 0;
	for(i=0;i<_viv_queue_count;i++)
	{
		if (_viv_queue_items[i].viewed)
		{
			count++;
		}
	}
	_viv_queue_viewed_count = count;
}

static void _viv_queue_rebuild_view(void)
{
	int i;

	_viv_queue_view_count = 0;
	_viv_queue_current_view_index = -1;
	if (_viv_queue_count <= 0)
	{
		return;
	}

	if (_viv_queue_view_alloc < _viv_queue_count)
	{
		int *next_buf = (int *)mem_alloc(sizeof(int) * (SIZE_T)_viv_queue_count);
		if (!next_buf)
		{
			return;
		}
		if (_viv_queue_view_indices)
		{
			mem_free(_viv_queue_view_indices);
		}
		_viv_queue_view_indices = next_buf;
		_viv_queue_view_alloc = _viv_queue_count;
	}

	for(i=0;i<_viv_queue_count;i++)
	{
		if (!_viv_queue_filter_unviewed || !_viv_queue_items[i].viewed || i == _viv_queue_current_index)
		{
			if (i == _viv_queue_current_index)
			{
				_viv_queue_current_view_index = _viv_queue_view_count;
			}
			_viv_queue_view_indices[_viv_queue_view_count++] = i;
		}
	}
}

static int _viv_queue_list_high(void)
{
	RECT rc;
	int h;
	if (!_viv_queue_hwnd) return 0;
	GetClientRect(_viv_queue_hwnd,&rc);
	h = (rc.bottom - rc.top) - _viv_queue_scale(_VIV_QUEUE_HEADER_HIGH) - _viv_queue_scale(4);
	return h > 0 ? h : 0;
}

static int _viv_queue_max_scroll(void)
{
	int total_h = _viv_queue_view_count * _viv_queue_scale(_VIV_QUEUE_ROW_HIGH);
	int view_h = _viv_queue_list_high();
	int max_s = total_h - view_h;
	return max_s > 0 ? max_s : 0;
}

static void _viv_queue_clamp_scroll(void)
{
	int max_s = _viv_queue_max_scroll();
	if (_viv_queue_scroll_y < 0) _viv_queue_scroll_y = 0;
	if (_viv_queue_scroll_y > max_s) _viv_queue_scroll_y = max_s;
}

static void _viv_queue_ensure_visible(int view_index)
{
	int row_h = _viv_queue_scale(_VIV_QUEUE_ROW_HIGH);
	int view_h = _viv_queue_list_high();
	int top_y;
	int bot_y;

	if (view_index < 0 || view_index >= _viv_queue_view_count || view_h <= 0)
	{
		return;
	}

	top_y = view_index * row_h;
	bot_y = top_y + row_h;
	if (top_y < _viv_queue_scroll_y)
	{
		_viv_queue_scroll_y = top_y;
	}
	else if (bot_y > _viv_queue_scroll_y + view_h)
	{
		_viv_queue_scroll_y = bot_y - view_h;
	}
	_viv_queue_clamp_scroll();
}

static void _viv_queue_rebuild(void)
{
	wchar_t dir_buf[STRING_SIZE];
	int preserve_viewed = 0;
	_viv_queue_entry_t *old_items = _viv_queue_items;
	int old_count = _viv_queue_count;
	int use_playlist = (_viv_playlist_start && _viv_playlist_count > 0) ? 1 : 0;

	*dir_buf = 0;
	if (*_viv_slot_current.fd.cFileName)
	{
		string_get_path_part(dir_buf,_viv_slot_current.fd.cFileName);
	}

	if (use_playlist)
	{
		preserve_viewed = (_viv_queue_from_playlist && old_count > 0) ? 1 : 0;
	}
	else if (*dir_buf && *_viv_queue_dir && _viv_icompare_filename(dir_buf,_viv_queue_dir) == 0)
	{
		preserve_viewed = 1;
	}

	_viv_queue_items = 0;
	_viv_queue_count = 0;
	_viv_queue_alloc = 0;
	_viv_queue_current_index = -1;
	_viv_queue_current_view_index = -1;
	_viv_queue_viewed_count = 0;

	if (use_playlist)
	{
		_viv_playlist_t *item;
		for(item=_viv_playlist_start;item;item=item->next)
		{
			if (!_viv_queue_push_fd(&item->fd))
			{
				break;
			}
		}
		_viv_queue_from_playlist = 1;
		_viv_queue_last_playlist_count = _viv_playlist_count;
		*_viv_queue_dir = 0;
	}
	else if (*dir_buf)
	{
		wchar_t search_buf[STRING_SIZE];
		WIN32_FIND_DATA fd;
		HANDLE h;

		string_copy(search_buf,dir_buf);
		string_cat_utf8(search_buf,(const utf8_t *)"\\*.*");
		h = FindFirstFileW(search_buf,&fd);
		if (h != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (_viv_is_valid_filename(&fd))
				{
					wchar_t full_buf[STRING_SIZE];
					fd.dwReserved0 = 0;
					fd.dwReserved1 = 0;
					string_copy(full_buf,dir_buf);
					string_cat_utf8(full_buf,(const utf8_t *)"\\");
					string_cat(full_buf,fd.cFileName);
					if (string_get_length(full_buf) < MAX_PATH)
					{
						string_copy_with_bufsize(fd.cFileName,MAX_PATH,full_buf);
						if (!_viv_queue_push_fd(&fd))
						{
							break;
						}
					}
				}
			} while (FindNextFileW(h,&fd));
			FindClose(h);
		}
		if (_viv_queue_count > 1)
		{
			qsort(_viv_queue_items,(SIZE_T)_viv_queue_count,sizeof(_viv_queue_entry_t),_viv_queue_entry_compare);
		}
		_viv_queue_from_playlist = 0;
		_viv_queue_last_playlist_count = 0;
		string_copy(_viv_queue_dir,dir_buf);
	}
	else
	{
		_viv_queue_from_playlist = 0;
		_viv_queue_last_playlist_count = 0;
		*_viv_queue_dir = 0;
	}

	if (preserve_viewed && old_items && old_count > 0)
	{
		_viv_queue_copy_viewed(old_items,old_count);
	}
	if (old_items)
	{
		mem_free(old_items);
	}
	_viv_queue_last_sort = (int)config_nav_sort;
	_viv_queue_last_sort_asc = (int)config_nav_sort_ascending;
	_viv_queue_list_dirty = 0;
	_viv_queue_hover_index = -1;
}

static void _viv_queue_resort(void)
{
	if (_viv_queue_count > 1)
	{
		qsort(_viv_queue_items,(SIZE_T)_viv_queue_count,sizeof(_viv_queue_entry_t),_viv_queue_entry_compare);
	}
	_viv_queue_last_sort = (int)config_nav_sort;
	_viv_queue_last_sort_asc = (int)config_nav_sort_ascending;
	_viv_queue_hover_index = -1;
}

static void _viv_queue_ensure_data(void)
{
	wchar_t cur_dir[STRING_SIZE];
	int use_playlist = (_viv_playlist_start && _viv_playlist_count > 0) ? 1 : 0;
	int i;
	int found = -1;
	int file_changed;
	int sort_changed;

	*cur_dir = 0;
	if (*_viv_slot_current.fd.cFileName)
	{
		string_get_path_part(cur_dir,_viv_slot_current.fd.cFileName);
	}

	if (_viv_queue_list_dirty ||
		use_playlist != _viv_queue_from_playlist ||
		(use_playlist && _viv_playlist_count != _viv_queue_last_playlist_count) ||
		(!use_playlist && _viv_icompare_filename(cur_dir,_viv_queue_dir) != 0))
	{
		_viv_queue_rebuild();
	}

	sort_changed = ((int)config_nav_sort != _viv_queue_last_sort ||
		(int)config_nav_sort_ascending != _viv_queue_last_sort_asc) ? 1 : 0;
	if (sort_changed)
	{
		_viv_queue_resort();
	}

	file_changed = (string_compare(_viv_queue_last_file,_viv_slot_current.fd.cFileName) != 0) ? 1 : 0;
	string_copy(_viv_queue_last_file,_viv_slot_current.fd.cFileName);

	if (*_viv_slot_current.fd.cFileName)
	{
		for(i=0;i<_viv_queue_count;i++)
		{
			if (string_compare(_viv_queue_items[i].fd.cFileName,_viv_slot_current.fd.cFileName) == 0)
			{
				found = i;
				_viv_queue_items[i].viewed = 1;
				break;
			}
		}
	}

	_viv_queue_current_index = found;
	_viv_queue_recount_viewed();
	_viv_queue_rebuild_view();
	if ((file_changed || sort_changed) && _viv_queue_current_view_index >= 0 && _viv_queue_visible)
	{
		_viv_queue_ensure_visible(_viv_queue_current_view_index);
	}
}

int _viv_queue_get_position(int *out_index,int *out_total)
{
	_viv_queue_ensure_data();
	if (out_index) *out_index = (_viv_queue_current_index >= 0) ? (_viv_queue_current_index + 1) : 0;
	if (out_total) *out_total = _viv_queue_count;
	return (_viv_queue_count > 0 && _viv_queue_current_index >= 0) ? 1 : 0;
}

static void _viv_queue_format_size(const WIN32_FIND_DATA *fd,wchar_t *out,int out_chars)
{
	LARGE_INTEGER size;
	size.HighPart = fd->nFileSizeHigh;
	size.LowPart = fd->nFileSizeLow;

	if (!out || out_chars <= 0) return;
	*out = 0;
	if (size.QuadPart <= 0) return;

	if (size.QuadPart < 1024)
	{
		string_printf(out,"%d B",(int)size.QuadPart);
	}
	else if (size.QuadPart < (((LONGLONG)1024 * 1024) - 512))
	{
		string_printf(out,"%d KB",(int)((size.QuadPart + 512) / 1024));
	}
	else if (size.QuadPart < (((LONGLONG)1024 * 1024 * 1024) - 52428))
	{
		LONGLONG tenths = (size.QuadPart * 10 + (1024 * 1024 / 2)) / (1024 * 1024);
		string_printf(out,"%d.%d MB",(int)(tenths / 10),(int)(tenths % 10));
	}
	else
	{
		LONGLONG tenths = (size.QuadPart * 10 + ((LONGLONG)1024 * 1024 * 1024 / 2)) / ((LONGLONG)1024 * 1024 * 1024);
		string_printf(out,"%d.%d GB",(int)(tenths / 10),(int)(tenths % 10));
	}
}

static void _viv_queue_get_close_rect(const RECT *client,RECT *out)
{
	int sz = _viv_queue_scale(_VIV_QUEUE_CLOSE_SIZE);
	int pad = _viv_queue_scale(_VIV_QUEUE_PAD_X);
	out->right = client->right - pad + _viv_queue_scale(4);
	out->left = out->right - sz;
	out->top = _viv_queue_scale(10);
	out->bottom = out->top + sz;
}

static void _viv_queue_get_filter_rect(const RECT *client,RECT *out)
{
	int pad = _viv_queue_scale(_VIV_QUEUE_PAD_X);
	(void)client;
	out->left = pad;
	out->right = out->left + _viv_queue_scale(74);
	out->top = _viv_queue_scale(64);
	out->bottom = out->top + _viv_queue_scale(22);
}

static void _viv_queue_get_sort_rect(const RECT *client,RECT *out)
{
	int pad = _viv_queue_scale(_VIV_QUEUE_PAD_X);
	out->right = client->right - pad;
	out->left = out->right - _viv_queue_scale(82);
	out->top = _viv_queue_scale(64);
	out->bottom = out->top + _viv_queue_scale(22);
}

static void _viv_queue_sort_label(wchar_t *out,int out_chars)
{
	int zh = _viv_queue_is_zh();
	const wchar_t *arrow = config_nav_sort_ascending ? L"\x2191" : L"\x2193";
	const wchar_t *name;
	(void)out_chars;

	switch(config_nav_sort)
	{
		case CONFIG_NAV_SORT_SIZE:
			name = zh ? L"\x5927\x5C0F" : L"Size";
			break;
		case CONFIG_NAV_SORT_DATE_MODIFIED:
			name = zh ? L"\x65F6\x95F4" : L"Date";
			break;
		case CONFIG_NAV_SORT_DATE_CREATED:
			name = zh ? L"\x521B\x5EFA" : L"Created";
			break;
		case CONFIG_NAV_SORT_FULL_PATH_AND_FILENAME:
			name = zh ? L"\x8DEF\x5F84" : L"Path";
			break;
		default:
			name = zh ? L"\x540D\x79F0" : L"Name";
			break;
	}
	string_printf(out,"%S %S",name,arrow);
}

static void _viv_queue_cycle_sort(void)
{
	switch(config_nav_sort)
	{
		case CONFIG_NAV_SORT_NAME:
			if (config_nav_sort_ascending)
			{
				config_nav_sort_ascending = 0;
			}
			else
			{
				config_nav_sort = CONFIG_NAV_SORT_SIZE;
				config_nav_sort_ascending = 1;
			}
			break;
		case CONFIG_NAV_SORT_SIZE:
			if (config_nav_sort_ascending)
			{
				config_nav_sort_ascending = 0;
			}
			else
			{
				config_nav_sort = CONFIG_NAV_SORT_DATE_MODIFIED;
				config_nav_sort_ascending = 0;
			}
			break;
		default:
			if (!config_nav_sort_ascending)
			{
				config_nav_sort_ascending = 1;
			}
			else
			{
				config_nav_sort = CONFIG_NAV_SORT_NAME;
				config_nav_sort_ascending = 1;
			}
			break;
	}
	_viv_queue_ensure_data();
}

static void _viv_queue_fill_round_rect(HDC hdc,const RECT *r,int radius,COLORREF color)
{
	HBRUSH br = CreateSolidBrush(color);
	HPEN pen = CreatePen(PS_SOLID,1,color);
	HGDIOBJ old_br = SelectObject(hdc,br);
	HGDIOBJ old_pen = SelectObject(hdc,pen);
	RoundRect(hdc,r->left,r->top,r->right,r->bottom,radius * 2,radius * 2);
	SelectObject(hdc,old_br);
	SelectObject(hdc,old_pen);
	DeleteObject(br);
	DeleteObject(pen);
}

static int _viv_queue_get_scrollbar_rects(const RECT *client,RECT *track_rc,RECT *thumb_rc,RECT *hit_rc)
{
	int max_scroll;
	int header_h;
	int row_h;
	int w;
	int h;
	int view_h;
	int total_h;
	int sb_w;
	int track_pad;
	int track_h;
	int thumb_h;
	int thumb_y;
	int hit_w;

	if (!client) return 0;
	max_scroll = _viv_queue_max_scroll();
	if (max_scroll <= 0) return 0;

	header_h = _viv_queue_scale(_VIV_QUEUE_HEADER_HIGH);
	row_h = _viv_queue_scale(_VIV_QUEUE_ROW_HIGH);
	w = client->right - client->left;
	h = client->bottom - client->top;
	view_h = h - header_h - _viv_queue_scale(4);
	total_h = _viv_queue_view_count * row_h;
	sb_w = _viv_queue_scale(_VIV_QUEUE_SCROLLBAR_WIDE);
	track_pad = _viv_queue_scale(4);
	track_h = view_h - track_pad * 2;
	if (track_h <= 0 || total_h <= 0 || view_h <= 0) return 0;

	thumb_h = (int)(((LONGLONG)track_h * view_h) / total_h);
	if (thumb_h < _viv_queue_scale(24)) thumb_h = _viv_queue_scale(24);
	if (thumb_h > track_h) thumb_h = track_h;
	thumb_y = header_h + track_pad + (int)(((LONGLONG)(track_h - thumb_h) * _viv_queue_scroll_y) / max_scroll);

	if (track_rc)
	{
		track_rc->right = client->right - _viv_queue_scale(4);
		track_rc->left = track_rc->right - sb_w;
		track_rc->top = client->top + header_h + track_pad;
		track_rc->bottom = track_rc->top + track_h;
	}
	if (thumb_rc)
	{
		thumb_rc->right = client->right - _viv_queue_scale(4);
		thumb_rc->left = thumb_rc->right - sb_w;
		thumb_rc->top = client->top + thumb_y;
		thumb_rc->bottom = thumb_rc->top + thumb_h;
	}
	if (hit_rc)
	{
		hit_w = _viv_queue_scale(16);
		if (hit_w < sb_w + _viv_queue_scale(6)) hit_w = sb_w + _viv_queue_scale(6);
		if (hit_w > w) hit_w = w;
		hit_rc->right = client->right;
		hit_rc->left = client->right - hit_w;
		hit_rc->top = client->top + header_h + track_pad;
		hit_rc->bottom = hit_rc->top + track_h;
	}
	return 1;
}

static int _viv_queue_set_scroll_from_thumb_top(int thumb_top,const RECT *track_rc,const RECT *thumb_rc)
{
	int track_h;
	int thumb_h;
	int range;
	int max_scroll;
	int rel;
	int new_scroll;

	track_h = track_rc->bottom - track_rc->top;
	thumb_h = thumb_rc->bottom - thumb_rc->top;
	range = track_h - thumb_h;
	max_scroll = _viv_queue_max_scroll();
	if (range <= 0 || max_scroll <= 0) return 0;

	rel = thumb_top - track_rc->top;
	if (rel < 0) rel = 0;
	if (rel > range) rel = range;
	new_scroll = (int)(((LONGLONG)rel * max_scroll + (range / 2)) / range);
	if (new_scroll < 0) new_scroll = 0;
	if (new_scroll > max_scroll) new_scroll = max_scroll;
	if (new_scroll == _viv_queue_scroll_y) return 0;
	_viv_queue_scroll_y = new_scroll;
	return 1;
}

static void _viv_queue_paint(HWND hwnd,HDC hdc_screen)
{
	RECT client;
	int w;
	int h;
	HDC hdc;
	HBITMAP bmp;
	HGDIOBJ old_bmp;
	HGDIOBJ old_font;
	RECT rc;
	RECT close_rc;
	RECT filter_rc;
	RECT sort_rc;
	COLORREF bg_header;
	COLORREF border_col;
	COLORREF text_col;
	COLORREF text2_col;
	COLORREF textoff_col;
	COLORREF hover_col;
	COLORREF accent_col;
	int header_h = _viv_queue_scale(_VIV_QUEUE_HEADER_HIGH);
	int row_h = _viv_queue_scale(_VIV_QUEUE_ROW_HIGH);
	int pad_x = _viv_queue_scale(_VIV_QUEUE_PAD_X);
	int prog_h = _viv_queue_scale(_VIV_QUEUE_PROGRESS_HIGH);
	int max_scroll;
	int vi;
	int first_idx;
	int last_idx;
	wchar_t buf[STRING_SIZE];
	wchar_t viewed_buf[STRING_SIZE];
	int percent = 0;
	int zh = _viv_queue_is_zh();

	GetClientRect(hwnd,&client);
	w = client.right - client.left;
	h = client.bottom - client.top;
	if (w <= 0 || h <= 0) return;

	_viv_queue_ensure_fonts();

	hdc = CreateCompatibleDC(hdc_screen);
	bmp = CreateCompatibleBitmap(hdc_screen,w,h);
	old_bmp = SelectObject(hdc,bmp);
	SetBkMode(hdc,TRANSPARENT);

	bg_header = viv_theme_color(VIV_TK_CHROME);
	border_col = viv_theme_color(VIV_TK_LINE);
	text_col = viv_theme_color(VIV_TK_TEXT);
	text2_col = viv_theme_color(VIV_TK_TEXT2);
	textoff_col = viv_theme_color(VIV_TK_TEXTOFF);
	hover_col = viv_theme_color(VIV_TK_HOVER);
	accent_col = viv_theme_color(VIV_TK_ACCENT);

	FillRect(hdc,&client,viv_theme_brush(VIV_TK_NAV_FACE));

	rc.left = 0; rc.top = 0; rc.right = w; rc.bottom = header_h;
	FillRect(hdc,&rc,viv_theme_brush(VIV_TK_CHROME));

	rc.left = 0; rc.top = header_h - 1; rc.right = w; rc.bottom = header_h;
	FillRect(hdc,&rc,viv_theme_brush(VIV_TK_CHROME_LINE));

	{
		HBRUSH bbr = CreateSolidBrush(border_col);
		FrameRect(hdc,&client,bbr);
		DeleteObject(bbr);
	}

	old_font = SelectObject(hdc,_viv_queue_font_title);
	SetTextColor(hdc,text_col);
	rc.left = pad_x; rc.top = _viv_queue_scale(11);
	rc.right = w - pad_x - _viv_queue_scale(28);
	rc.bottom = _viv_queue_scale(32);
	string_copy_utf8_string(buf,localization_get_string(LOCALIZATION_ID_IMAGE_QUEUE));
	DrawTextW(hdc,buf,-1,&rc,DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	_viv_queue_get_close_rect(&client,&close_rc);
	if (_viv_queue_hover_ctl == _VIV_QUEUE_HIT_CLOSE)
	{
		_viv_queue_fill_round_rect(hdc,&close_rc,_viv_queue_scale(5),hover_col);
	}
	{
		HPEN xpen = CreatePen(PS_SOLID,1,(_viv_queue_hover_ctl == _VIV_QUEUE_HIT_CLOSE) ? text_col : text2_col);
		HGDIOBJ old_pen = SelectObject(hdc,xpen);
		int cx = (close_rc.left + close_rc.right) / 2;
		int cy = (close_rc.top + close_rc.bottom) / 2;
		int d = _viv_queue_scale(4);
		MoveToEx(hdc,cx - d,cy - d,0);
		LineTo(hdc,cx + d + 1,cy + d + 1);
		MoveToEx(hdc,cx + d,cy - d,0);
		LineTo(hdc,cx - d - 1,cy + d + 1);
		SelectObject(hdc,old_pen);
		DeleteObject(xpen);
	}

	if (_viv_queue_count > 0 && _viv_queue_current_index >= 0)
	{
		percent = ((_viv_queue_current_index + 1) * 100) / _viv_queue_count;
		string_printf(buf,localization_get_string(LOCALIZATION_ID_QUEUE_PROGRESS_FORMAT),_viv_queue_current_index + 1,_viv_queue_count,percent);
	}
	else if (_viv_queue_count > 0)
	{
		string_printf(buf,localization_get_string(LOCALIZATION_ID_QUEUE_PROGRESS_FORMAT),0,_viv_queue_count,0);
	}
	else
	{
		string_copy_utf8_string(buf,localization_get_string(LOCALIZATION_ID_QUEUE_EMPTY));
	}

	SelectObject(hdc,_viv_queue_font_small);
	SetTextColor(hdc,text2_col);
	rc.left = pad_x; rc.top = _viv_queue_scale(34);
	rc.right = w / 2 + _viv_queue_scale(20);
	rc.bottom = _viv_queue_scale(50);
	DrawTextW(hdc,buf,-1,&rc,DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	if (_viv_queue_count > 0)
	{
		string_printf(viewed_buf,localization_get_string(LOCALIZATION_ID_QUEUE_VIEWED_FORMAT),_viv_queue_viewed_count,_viv_queue_count);
		rc.left = w / 2 - _viv_queue_scale(10);
		rc.right = w - pad_x;
		DrawTextW(hdc,viewed_buf,-1,&rc,DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	}

	{
		RECT track;
		track.left = pad_x;
		track.right = w - pad_x;
		track.top = _viv_queue_scale(54);
		track.bottom = track.top + prog_h;
		_viv_queue_fill_round_rect(hdc,&track,prog_h / 2,viv_theme_color(VIV_TK_CHROME_LINE));
		if (_viv_queue_count > 0 && _viv_queue_current_index >= 0)
		{
			int track_w = track.right - track.left;
			int fill_w = (track_w * (_viv_queue_current_index + 1)) / _viv_queue_count;
			if (fill_w < prog_h) fill_w = prog_h;
			if (fill_w > track_w) fill_w = track_w;
			track.right = track.left + fill_w;
			_viv_queue_fill_round_rect(hdc,&track,prog_h / 2,accent_col);
		}
	}

	// filter chip: All / Unread
	_viv_queue_get_filter_rect(&client,&filter_rc);
	_viv_queue_fill_round_rect(
		hdc,&filter_rc,_viv_queue_scale(5),
		_viv_queue_filter_unviewed ? accent_col : ((_viv_queue_hover_ctl == _VIV_QUEUE_HIT_FILTER) ? hover_col : viv_theme_color(VIV_TK_NAV_FACE))
	);
	SetTextColor(hdc,_viv_queue_filter_unviewed ? viv_theme_color(VIV_TK_CHROME) : text2_col);
	string_copy(buf,_viv_queue_filter_unviewed ? (zh ? L"\x672A\x770B" : L"Unread") : (zh ? L"\x5168\x90E8" : L"All"));
	DrawTextW(hdc,buf,-1,&filter_rc,DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	// sort chip synced with config_nav_sort / config_nav_sort_ascending
	_viv_queue_get_sort_rect(&client,&sort_rc);
	_viv_queue_fill_round_rect(
		hdc,&sort_rc,_viv_queue_scale(5),
		(_viv_queue_hover_ctl == _VIV_QUEUE_HIT_SORT) ? hover_col : viv_theme_color(VIV_TK_NAV_FACE)
	);
	SetTextColor(hdc,(_viv_queue_hover_ctl == _VIV_QUEUE_HIT_SORT) ? text_col : text2_col);
	_viv_queue_sort_label(buf,STRING_SIZE);
	DrawTextW(hdc,buf,-1,&sort_rc,DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	SaveDC(hdc);
	IntersectClipRect(hdc,1,header_h,w - 1,h - 1);

	if (_viv_queue_view_count <= 0)
	{
		SelectObject(hdc,_viv_queue_font_body);
		SetTextColor(hdc,textoff_col);
		rc.left = pad_x; rc.right = w - pad_x;
		rc.top = header_h + _viv_queue_scale(32);
		rc.bottom = rc.top + _viv_queue_scale(28);
		if (_viv_queue_count > 0 && _viv_queue_filter_unviewed)
		{
			string_copy(buf,zh ? L"\x5DF2\x5168\x90E8\x6D4F\x89C8" : L"All images viewed");
		}
		else
		{
			string_copy_utf8_string(buf,localization_get_string(LOCALIZATION_ID_QUEUE_EMPTY));
		}
		DrawTextW(hdc,buf,-1,&rc,DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	}
	else
	{
		int sb_reserve = (_viv_queue_max_scroll() > 0) ? _viv_queue_scale(10) : 0;
		first_idx = _viv_queue_scroll_y / row_h;
		last_idx = (_viv_queue_scroll_y + (h - header_h)) / row_h + 1;
		if (first_idx < 0) first_idx = 0;
		if (last_idx > _viv_queue_view_count) last_idx = _viv_queue_view_count;

		for(vi=first_idx;vi<last_idx;vi++)
		{
			int i = _viv_queue_view_indices[vi];
			int is_current = (i == _viv_queue_current_index);
			int is_hover = (vi == _viv_queue_hover_index);
			int is_viewed = _viv_queue_items[i].viewed ? 1 : 0;
			int y = header_h + vi * row_h - _viv_queue_scroll_y;
			const wchar_t *fname = string_get_filename_part(_viv_queue_items[i].fd.cFileName);
			wchar_t idx_buf[32];
			wchar_t sz_buf[64];
			RECT row_rc;
			RECT accent_bar;
			RECT text_rc;
			RECT dot_rc;

			row_rc.left = _viv_queue_scale(6);
			row_rc.right = w - _viv_queue_scale(6) - sb_reserve;
			row_rc.top = y + _viv_queue_scale(2);
			row_rc.bottom = y + row_h - _viv_queue_scale(2);

			if (is_current)
			{
				_viv_queue_fill_round_rect(hdc,&row_rc,_viv_queue_scale(6),hover_col);
				accent_bar.left = row_rc.left;
				accent_bar.right = accent_bar.left + _viv_queue_scale(3);
				accent_bar.top = row_rc.top + _viv_queue_scale(6);
				accent_bar.bottom = row_rc.bottom - _viv_queue_scale(6);
				_viv_queue_fill_round_rect(hdc,&accent_bar,_viv_queue_scale(1),accent_col);
			}
			else if (is_hover)
			{
				_viv_queue_fill_round_rect(hdc,&row_rc,_viv_queue_scale(6),bg_header);
			}

			dot_rc.left = row_rc.left + _viv_queue_scale(9);
			dot_rc.top = (row_rc.top + row_rc.bottom) / 2 - _viv_queue_scale(3);
			dot_rc.right = dot_rc.left + _viv_queue_scale(6);
			dot_rc.bottom = dot_rc.top + _viv_queue_scale(6);
			_viv_queue_fill_round_rect(
				hdc,&dot_rc,_viv_queue_scale(3),
				is_current ? accent_col : (is_viewed ? text2_col : viv_theme_color(VIV_TK_CHROME_LINE))
			);

			string_printf(idx_buf,"%d",i + 1);
			SelectObject(hdc,_viv_queue_font_small);
			SetTextColor(hdc,is_current ? text_col : textoff_col);
			text_rc.left = dot_rc.right + _viv_queue_scale(6);
			text_rc.right = text_rc.left + _viv_queue_scale(26);
			text_rc.top = row_rc.top;
			text_rc.bottom = row_rc.bottom;
			DrawTextW(hdc,idx_buf,-1,&text_rc,DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

			_viv_queue_format_size(&_viv_queue_items[i].fd,sz_buf,64);
			SetTextColor(hdc,textoff_col);
			text_rc.right = row_rc.right - _viv_queue_scale(8);
			text_rc.left = text_rc.right - _viv_queue_scale(54);
			DrawTextW(hdc,sz_buf,-1,&text_rc,DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

			SelectObject(hdc,is_current ? _viv_queue_font_bold : _viv_queue_font_body);
			SetTextColor(hdc,is_current ? text_col : (is_viewed ? text2_col : text_col));
			text_rc.left = dot_rc.right + _viv_queue_scale(36);
			text_rc.right = row_rc.right - _viv_queue_scale(64);
			DrawTextW(hdc,fname,-1,&text_rc,DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
		}
	}

	max_scroll = _viv_queue_max_scroll();
	if (max_scroll > 0)
	{
		RECT sb;
		int sb_w;
		COLORREF sb_col;
		if (_viv_queue_get_scrollbar_rects(&client,0,&sb,0))
		{
			sb_w = sb.right - sb.left;
			sb_col = (_viv_queue_sb_drag || _viv_queue_hover_ctl == _VIV_QUEUE_HIT_SCROLLBAR) ? text2_col : viv_theme_color(VIV_TK_CHROME_LINE);
			_viv_queue_fill_round_rect(hdc,&sb,sb_w / 2,sb_col);
		}
	}

	RestoreDC(hdc,-1);
	SelectObject(hdc,old_font);

	BitBlt(hdc_screen,0,0,w,h,hdc,0,0,SRCCOPY);
	SelectObject(hdc,old_bmp);
	DeleteObject(bmp);
	DeleteDC(hdc);
}

static void _viv_queue_touch_reset(void)
{
	if (_viv_queue_drag_active || _viv_queue_sb_drag)
	{
		// the drag owns the mouse capture: the popup can hide (or lose
		// the foreground) in the middle of it, and a hidden popup that
		// still holds the capture swallows the next mouse-up. the scrollbar
		// thumb drag takes the capture too, so it rides the same release.
		ReleaseCapture();
	}

	_viv_queue_touch_last_y = 0;
	_viv_queue_touch_have = 0;
	_viv_queue_drag_active = 0;
	_viv_queue_drag_moved = 0;
	_viv_queue_sb_drag = 0;
	_viv_queue_sb_grab_offset = 0;
}

static int _viv_queue_on_gesture(HWND hwnd,void *gesture_info_handle)
{
	os_GestureInfo_t gesture_info;
	DWORD flags;
	int y;

	if ((!os_GetGestureInfo) || (!gesture_info_handle))
	{
		return 0;
	}

	os_zero_memory(&gesture_info,sizeof(gesture_info));
	gesture_info.cbSize = sizeof(gesture_info);

	if (!os_GetGestureInfo(gesture_info_handle,&gesture_info))
	{
		return 0;
	}

	flags = gesture_info.dwFlags;
	y = (int)gesture_info.ptsLocation.y;

	switch(gesture_info.dwID)
	{
		case 1: // GID_BEGIN
		case 2: // GID_END
			_viv_queue_touch_reset();
			return 0;

		case 4: // GID_PAN (single-finger vertical pan with inertia)
		{
			if (_viv_queue_max_scroll() <= 0)
			{
				_viv_queue_touch_reset();
				return 0;
			}

			if (flags & 0x01) // GF_BEGIN
			{
				_viv_queue_touch_last_y = y;
				_viv_queue_touch_have = 1;
			}
			else
			if (_viv_queue_touch_have)
			{
				int dy;

				dy = y - _viv_queue_touch_last_y;
				_viv_queue_touch_last_y = y;

				if (dy)
				{
					_viv_queue_scroll_y -= dy;
					_viv_queue_clamp_scroll();
					InvalidateRect(hwnd,0,FALSE);
				}
			}

			if (flags & 0x04) // GF_END
			{
				_viv_queue_touch_reset();
			}
			break;
		}

		default:
			return 0;
	}

	if (os_CloseGestureInfoHandle)
	{
		os_CloseGestureInfoHandle(gesture_info_handle);
	}

	return 1;
}

static LRESULT CALLBACK _viv_queue_wndproc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
	switch(msg)
	{
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hwnd,&ps);
			_viv_queue_paint(hwnd,hdc);
			EndPaint(hwnd,&ps);
			return 0;
		}
		case WM_ERASEBKGND:
			return 1;

		case WM_ACTIVATE:
			if (LOWORD(wParam) == WA_INACTIVE && _viv_queue_visible)
			{
				_viv_queue_touch_reset();
				_viv_queue_hide();
				return 0;
			}
			break;

		case WM_KEYDOWN:
			if (wParam == VK_ESCAPE)
			{
				_viv_queue_hide();
				if (_viv_hwnd) SetFocus(_viv_hwnd);
				return 0;
			}
			break;

		case WM_SIZE:
			_viv_queue_clamp_scroll();
			InvalidateRect(hwnd,0,FALSE);
			return 0;

		case WM_GESTURENOTIFY:
		{
			os_GestureConfig_t gesture_configs[1];

			if (_viv_queue_max_scroll() <= 0)
			{
				_viv_queue_touch_reset();
				if (os_SetGestureConfig)
				{
					gesture_configs[0].dwID = _VIV_GID_PAN;
					gesture_configs[0].dwWant = 0;
					gesture_configs[0].dwBlock = _VIV_GC_PAN;
					os_SetGestureConfig(hwnd,0,1,gesture_configs,sizeof(os_GestureConfig_t));
				}
			}
			else
			if (os_SetGestureConfig)
			{
				gesture_configs[0].dwID = _VIV_GID_PAN;
				gesture_configs[0].dwWant = _VIV_GC_PAN | _VIV_GC_PAN_SINGLE_VERT | _VIV_GC_PAN_INERTIA;
				gesture_configs[0].dwBlock = _VIV_GC_PAN_SINGLE_HORZ | _VIV_GC_PAN_GUTTER;
				os_SetGestureConfig(hwnd,0,1,gesture_configs,sizeof(os_GestureConfig_t));
			}
			break;
		}

		case WM_GESTURE:
		{
			if ((lParam) && (_viv_queue_on_gesture(hwnd,(void *)lParam)))
			{
				return 0;
			}
			break;
		}

		case WM_TABLET_QUERYSYSTEMGESTURESTATUS:
			// the press-and-hold wait circle and the flick navigation
			// both fight the queue's own touch scroll.
			return _VIV_TABLET_DISABLE_PRESSANDHOLD | _VIV_TABLET_DISABLE_FLICKS;

		case WM_MOUSEWHEEL:
		{
			int delta = GET_WHEEL_DELTA_WPARAM(wParam);
			int step = _viv_queue_scale(_VIV_QUEUE_ROW_HIGH) * 3;
			_viv_queue_scroll_y -= (delta * step) / WHEEL_DELTA;
			_viv_queue_clamp_scroll();
			InvalidateRect(hwnd,0,FALSE);
			return 0;
		}

		case WM_MOUSEMOVE:
		{
			POINT pt;
			RECT client;
			RECT r;
			int header_h = _viv_queue_scale(_VIV_QUEUE_HEADER_HIGH);
			int row_h = _viv_queue_scale(_VIV_QUEUE_ROW_HIGH);
			int new_ctl = _VIV_QUEUE_HIT_NONE;
			int new_hover = -1;

			if (_viv_queue_sb_drag)
			{
				int cur_y;
				RECT track_rc;
				RECT thumb_rc;
				cur_y = (short)HIWORD(lParam);
				GetClientRect(hwnd,&client);
				if (_viv_queue_get_scrollbar_rects(&client,&track_rc,&thumb_rc,0))
				{
					if (_viv_queue_set_scroll_from_thumb_top(cur_y - _viv_queue_sb_grab_offset,&track_rc,&thumb_rc))
					{
						InvalidateRect(hwnd,0,FALSE);
					}
				}
				return 0;
			}

			if (_viv_queue_drag_active)
			{
				int cur_y;
				int dy;
				cur_y = (short)HIWORD(lParam);
				if (!_viv_queue_drag_moved)
				{
					int drag_delta = cur_y - _viv_queue_drag_start_y;
					int drag_threshold = _viv_queue_scale(6);

					if ((drag_delta >= drag_threshold) || (drag_delta <= -drag_threshold))
					{
						_viv_queue_drag_moved = 1;
					}
				}
				if (_viv_queue_drag_moved)
				{
					dy = cur_y - _viv_queue_drag_last_y;
					_viv_queue_drag_last_y = cur_y;
					if (dy)
					{
						_viv_queue_scroll_y -= dy;
						_viv_queue_clamp_scroll();
						InvalidateRect(hwnd,0,FALSE);
					}
					return 0;
				}
				_viv_queue_drag_last_y = cur_y;
				return 0;
			}

			if (!_viv_queue_tracking_mouse)
			{
				TRACKMOUSEEVENT tme;
				tme.cbSize = sizeof(tme);
				tme.dwFlags = TME_LEAVE;
				tme.hwndTrack = hwnd;
				tme.dwHoverTime = 0;
				TrackMouseEvent(&tme);
				_viv_queue_tracking_mouse = 1;
			}

			pt.x = (short)LOWORD(lParam);
			pt.y = (short)HIWORD(lParam);
			GetClientRect(hwnd,&client);

			_viv_queue_get_close_rect(&client,&r);
			if (PtInRect(&r,pt))
			{
				new_ctl = _VIV_QUEUE_HIT_CLOSE;
			}
			else
			{
				_viv_queue_get_filter_rect(&client,&r);
				if (PtInRect(&r,pt))
				{
					new_ctl = _VIV_QUEUE_HIT_FILTER;
				}
				else
				{
					_viv_queue_get_sort_rect(&client,&r);
					if (PtInRect(&r,pt))
					{
						new_ctl = _VIV_QUEUE_HIT_SORT;
					}
				}
			}

			if (new_ctl == _VIV_QUEUE_HIT_NONE && _viv_queue_get_scrollbar_rects(&client,0,0,&r) && PtInRect(&r,pt))
			{
				new_ctl = _VIV_QUEUE_HIT_SCROLLBAR;
			}
			else if (new_ctl == _VIV_QUEUE_HIT_NONE && pt.y >= header_h)
			{
				int vi = (pt.y - header_h + _viv_queue_scroll_y) / row_h;
				if (vi >= 0 && vi < _viv_queue_view_count)
				{
					new_hover = vi;
				}
			}

			if (new_ctl != _viv_queue_hover_ctl || new_hover != _viv_queue_hover_index)
			{
				_viv_queue_hover_ctl = new_ctl;
				_viv_queue_hover_index = new_hover;
				InvalidateRect(hwnd,0,FALSE);
			}
			return 0;
		}

		case WM_MOUSELEAVE:
			_viv_queue_tracking_mouse = 0;
			if (_viv_queue_hover_ctl != _VIV_QUEUE_HIT_NONE || _viv_queue_hover_index >= 0)
			{
				_viv_queue_hover_ctl = _VIV_QUEUE_HIT_NONE;
				_viv_queue_hover_index = -1;
				InvalidateRect(hwnd,0,FALSE);
			}
			return 0;

		case WM_LBUTTONDOWN:
		{
			POINT pt;
			RECT client;
			RECT r;
			int header_h = _viv_queue_scale(_VIV_QUEUE_HEADER_HIGH);
			int row_h = _viv_queue_scale(_VIV_QUEUE_ROW_HIGH);

			_viv_queue_touch_reset();

			pt.x = (short)LOWORD(lParam);
			pt.y = (short)HIWORD(lParam);
			GetClientRect(hwnd,&client);

			_viv_queue_get_close_rect(&client,&r);
			if (PtInRect(&r,pt))
			{
				_viv_queue_hide();
				if (_viv_hwnd) SetFocus(_viv_hwnd);
				return 0;
			}

			_viv_queue_get_filter_rect(&client,&r);
			if (PtInRect(&r,pt))
			{
				_viv_queue_filter_unviewed = _viv_queue_filter_unviewed ? 0 : 1;
				_viv_queue_scroll_y = 0;
				_viv_queue_hover_index = -1;
				_viv_queue_rebuild_view();
				if (_viv_queue_current_view_index >= 0)
				{
					_viv_queue_ensure_visible(_viv_queue_current_view_index);
				}
				InvalidateRect(hwnd,0,FALSE);
				return 0;
			}

			_viv_queue_get_sort_rect(&client,&r);
			if (PtInRect(&r,pt))
			{
				_viv_queue_cycle_sort();
				InvalidateRect(hwnd,0,FALSE);
				return 0;
			}

			if (_viv_queue_get_scrollbar_rects(&client,&r,0,0))
			{
				RECT thumb_rc;
				RECT hit_rc;
				if (_viv_queue_get_scrollbar_rects(&client,&r,&thumb_rc,&hit_rc) && PtInRect(&hit_rc,pt))
				{
					if (pt.y >= thumb_rc.top && pt.y < thumb_rc.bottom)
					{
						_viv_queue_sb_grab_offset = pt.y - thumb_rc.top;
					}
					else
					{
						_viv_queue_sb_grab_offset = (thumb_rc.bottom - thumb_rc.top) / 2;
						_viv_queue_set_scroll_from_thumb_top(pt.y - _viv_queue_sb_grab_offset,&r,&thumb_rc);
					}
					_viv_queue_sb_drag = 1;
					_viv_queue_hover_ctl = _VIV_QUEUE_HIT_SCROLLBAR;
					_viv_queue_hover_index = -1;
					SetCapture(hwnd);
					InvalidateRect(hwnd,0,FALSE);
					return 0;
				}
			}

			if (pt.y >= header_h)
			{
				if (_viv_queue_max_scroll() > 0)
				{
					_viv_queue_drag_active = 1;
					_viv_queue_drag_moved = 0;
					_viv_queue_drag_start_y = pt.y;
					_viv_queue_drag_last_y = pt.y;
					SetCapture(hwnd);
				}
				else
				{
					int vi = (pt.y - header_h + _viv_queue_scroll_y) / row_h;
					if (vi >= 0 && vi < _viv_queue_view_count)
					{
						int idx = _viv_queue_view_indices[vi];
						WIN32_FIND_DATA target;
						os_copy_memory(&target,&_viv_queue_items[idx].fd,sizeof(WIN32_FIND_DATA));
						_viv_open(&target,0);
						_viv_queue_hide();
						if (_viv_hwnd) SetFocus(_viv_hwnd);
					}
				}
			}
			return 0;
		}

		case WM_LBUTTONUP:
		{
			if (_viv_queue_sb_drag)
			{
				_viv_queue_sb_drag = 0;
				_viv_queue_sb_grab_offset = 0;
				ReleaseCapture();
				InvalidateRect(hwnd,0,FALSE);
				return 0;
			}
			if (_viv_queue_drag_active)
			{
				int moved = _viv_queue_drag_moved;
				int header_h = _viv_queue_scale(_VIV_QUEUE_HEADER_HIGH);
				int row_h = _viv_queue_scale(_VIV_QUEUE_ROW_HIGH);
				POINT pt;

				_viv_queue_drag_active = 0;
				_viv_queue_drag_moved = 0;
				ReleaseCapture();

				if (!moved)
				{
					pt.x = (short)LOWORD(lParam);
					pt.y = (short)HIWORD(lParam);
					if (pt.y >= header_h)
					{
						int vi = (pt.y - header_h + _viv_queue_scroll_y) / row_h;
						if (vi >= 0 && vi < _viv_queue_view_count)
						{
							int idx = _viv_queue_view_indices[vi];
							WIN32_FIND_DATA target;
							os_copy_memory(&target,&_viv_queue_items[idx].fd,sizeof(WIN32_FIND_DATA));
							_viv_open(&target,0);
							_viv_queue_hide();
							if (_viv_hwnd) SetFocus(_viv_hwnd);
						}
					}
				}
				return 0;
			}
			break;
		}

		case WM_CAPTURECHANGED:
			_viv_queue_sb_drag = 0;
			_viv_queue_sb_grab_offset = 0;
			_viv_queue_drag_active = 0;
			_viv_queue_drag_moved = 0;
			break;

		case WM_SETCURSOR:
			if (_viv_queue_hover_ctl == _VIV_QUEUE_HIT_SCROLLBAR || _viv_queue_sb_drag)
			{
				SetCursor(LoadCursor(0,IDC_ARROW));
				return TRUE;
			}
			if (_viv_queue_hover_ctl != _VIV_QUEUE_HIT_NONE || _viv_queue_hover_index >= 0)
			{
				SetCursor(LoadCursor(0,IDC_HAND));
				return TRUE;
			}
			break;
	}
	return DefWindowProcW(hwnd,msg,wParam,lParam);
}

void _viv_queue_create(HWND parent)
{
	if (_viv_queue_hwnd) return;

	if (!_viv_queue_class)
	{
		WNDCLASSEXW wc;
		os_zero_memory(&wc,sizeof(wc));
		wc.cbSize = sizeof(wc);
		wc.lpfnWndProc = _viv_queue_wndproc;
		wc.hInstance = GetModuleHandle(0);
		wc.hCursor = LoadCursor(0,IDC_ARROW);
		wc.lpszClassName = _VIV_QUEUE_CLASS_NAME;
		_viv_queue_class = RegisterClassExW(&wc);
	}

	_viv_queue_hwnd = CreateWindowExW(
		WS_EX_TOOLWINDOW,
		_VIV_QUEUE_CLASS_NAME,L"",
		WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
		0,0,0,0,parent,0,GetModuleHandle(0),0
	);
	os_window_corner_round(_viv_queue_hwnd,1);
	_viv_queue_list_dirty = 1;
}

void _viv_queue_destroy(void)
{
	_viv_queue_visible = 0;
	if (_viv_queue_hwnd)
	{
		DestroyWindow(_viv_queue_hwnd);
		_viv_queue_hwnd = 0;
	}
	_viv_queue_free_items();
	if (_viv_queue_font_title) { DeleteObject(_viv_queue_font_title); _viv_queue_font_title = 0; }
	if (_viv_queue_font_body)  { DeleteObject(_viv_queue_font_body);  _viv_queue_font_body = 0; }
	if (_viv_queue_font_small) { DeleteObject(_viv_queue_font_small); _viv_queue_font_small = 0; }
	if (_viv_queue_font_bold)  { DeleteObject(_viv_queue_font_bold);  _viv_queue_font_bold = 0; }
	_viv_queue_font_dpi = 0;
}

void _viv_queue_hide(void)
{
	_viv_queue_touch_reset();
	_viv_queue_visible = 0;
	config_show_queue = 0;
	if (_viv_queue_hwnd)
	{
		ShowWindow(_viv_queue_hwnd,SW_HIDE);
	}
}

void _viv_queue_show(int show)
{
	if (!show)
	{
		_viv_queue_hide();
		return;
	}
	_viv_queue_toggle_at(0,0);
}

int _viv_queue_is_visible(void)
{
	return (_viv_queue_visible && _viv_queue_hwnd) ? 1 : 0;
}

void _viv_queue_invalidate_list(void)
{
	_viv_queue_list_dirty = 1;
	_viv_queue_ensure_data();
	if (_viv_queue_visible && _viv_queue_hwnd)
	{
		InvalidateRect(_viv_queue_hwnd,0,FALSE);
	}
}

void _viv_queue_sync_current(void)
{
	_viv_queue_ensure_data();
	if (_viv_queue_visible && _viv_queue_hwnd)
	{
		InvalidateRect(_viv_queue_hwnd,0,FALSE);
	}
}

void _viv_queue_theme_changed(void)
{
	if (_viv_queue_hwnd)
	{
		InvalidateRect(_viv_queue_hwnd,0,FALSE);
	}
}

void _viv_queue_toggle_at(HWND anchor_hwnd,const RECT *anchor_rect)
{
	int pw;
	int ph;
	int desired_h;
	int px;
	int py;
	int gap;
	RECT anchor_screen;
	MONITORINFO mi;
	HMONITOR hmon;

	if (_viv_queue_visible)
	{
		_viv_queue_hide();
		return;
	}

	if (!_viv_queue_hwnd && _viv_hwnd)
	{
		_viv_queue_create(_viv_hwnd);
	}
	if (!_viv_queue_hwnd)
	{
		return;
	}

	_viv_queue_ensure_data();

	pw = _viv_queue_scale(VIV_QUEUE_POPUP_WIDTH);
	desired_h = _viv_queue_scale(_VIV_QUEUE_HEADER_HIGH) + _viv_queue_scale(10) +
		((_viv_queue_view_count > 0 ? _viv_queue_view_count : 2) * _viv_queue_scale(_VIV_QUEUE_ROW_HIGH));
	ph = _viv_queue_scale(VIV_QUEUE_POPUP_HEIGHT);
	if (desired_h < ph) ph = desired_h;
	gap = _viv_queue_scale(_VIV_QUEUE_ANCHOR_GAP);

	if (anchor_hwnd && anchor_rect)
	{
		POINT tl = {anchor_rect->left,anchor_rect->top};
		POINT br = {anchor_rect->right,anchor_rect->bottom};
		ClientToScreen(anchor_hwnd,&tl);
		ClientToScreen(anchor_hwnd,&br);
		anchor_screen.left = tl.x;
		anchor_screen.top = tl.y;
		anchor_screen.right = br.x;
		anchor_screen.bottom = br.y;
	}
	else if (_viv_hwnd)
	{
		GetClientRect(_viv_hwnd,&anchor_screen);
		ClientToScreen(_viv_hwnd,(POINT *)&anchor_screen.left);
		ClientToScreen(_viv_hwnd,(POINT *)&anchor_screen.right);
		anchor_screen.top = anchor_screen.bottom - _viv_queue_scale(28);
	}
	else
	{
		SetRect(&anchor_screen,100,400,200,428);
	}

	px = anchor_screen.left;
	py = anchor_screen.top - ph - gap;

	os_zero_memory(&mi,sizeof(mi));
	mi.cbSize = sizeof(mi);
	hmon = MonitorFromRect(&anchor_screen,MONITOR_DEFAULTTONEAREST);
	if (GetMonitorInfoW(hmon,&mi))
	{
		if (px + pw > mi.rcWork.right) px = mi.rcWork.right - pw;
		if (px < mi.rcWork.left) px = mi.rcWork.left;
		if (py < mi.rcWork.top) py = anchor_screen.bottom + gap;
		if (py + ph > mi.rcWork.bottom) ph = mi.rcWork.bottom - py;
	}

	_viv_queue_visible = 1;
	config_show_queue = 1;
	SetWindowPos(_viv_queue_hwnd,HWND_TOPMOST,px,py,pw,ph,SWP_SHOWWINDOW);
	if (_viv_queue_current_view_index >= 0)
	{
		_viv_queue_ensure_visible(_viv_queue_current_view_index);
	}
	InvalidateRect(_viv_queue_hwnd,0,FALSE);
	SetForegroundWindow(_viv_queue_hwnd);
}

void _viv_queue_toggle(void)
{
	_viv_queue_toggle_at(0,0);
}
