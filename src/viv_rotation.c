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
// Temporary rotation/flip previews and their worker lifecycle.
#include "viv.h"
#include "viv_state.h"
#include "viv_anim.h"
#include "viv_chrome.h"
#include "viv_dialogs.h"
#include "viv_render.h"
#include "viv_rotation.h"
#include "viv_toolbar.h"
#include "viv_view.h"

#define _VIV_ROTATION_ANIM_MS 180

static int _viv_rotation_anim_on = 0;
static DWORD _viv_rotation_anim_start_tick = 0;
static float _viv_rotation_anim_start_angle = 0.0f;
static float _viv_rotation_anim_start_sx = 1.0f;
static float _viv_rotation_anim_start_sy = 1.0f;
static float _viv_rotation_anim_start_scale = 1.0f;

int _viv_rotation_anim_active(void)
{
	return _viv_rotation_anim_on;
}

void _viv_rotation_anim_stop(void)
{
	if (_viv_rotation_anim_on)
	{
		_viv_rotation_anim_on = 0;
		if (_viv_hwnd) KillTimer(_viv_hwnd,VIV_ID_ROTATION_ANIM_TIMER);
	}
}

void _viv_rotation_anim_tick(void)
{
	DWORD elapsed;
	if (!_viv_rotation_anim_on) return;
	elapsed = GetTickCount() - _viv_rotation_anim_start_tick;
	if (elapsed >= _VIV_ROTATION_ANIM_MS)
		_viv_rotation_anim_stop();
	if (_viv_hwnd) InvalidateRect(_viv_hwnd,0,FALSE);
}

void _viv_rotation_anim_transform(float *pangle_deg,float *psx,float *psy)
{
	DWORD elapsed;
	float u,inv,p,scale,sx,sy;
	if (!_viv_rotation_anim_on)
	{
		*pangle_deg = 0.0f;
		*psx = 1.0f;
		*psy = 1.0f;
		return;
	}
	elapsed = GetTickCount() - _viv_rotation_anim_start_tick;
	u = elapsed >= _VIV_ROTATION_ANIM_MS ? 1.0f : (float)elapsed / (float)_VIV_ROTATION_ANIM_MS;
	inv = 1.0f - u;
	p = 1.0f - inv * inv * inv; // cubic ease-out
	*pangle_deg = _viv_rotation_anim_start_angle * (1.0f - p);
	scale = _viv_rotation_anim_start_scale + (1.0f - _viv_rotation_anim_start_scale) * p;
	sx = _viv_rotation_anim_start_sx + (1.0f - _viv_rotation_anim_start_sx) * p;
	sy = _viv_rotation_anim_start_sy + (1.0f - _viv_rotation_anim_start_sy) * p;
	if (sx >= 0.0f && sx < 0.02f) sx = 0.02f;
	else if (sx < 0.0f && sx > -0.02f) sx = -0.02f;
	if (sy >= 0.0f && sy < 0.02f) sy = 0.02f;
	else if (sy < 0.0f && sy > -0.02f) sy = -0.02f;
	*psx = sx * scale;
	*psy = sy * scale;
}

void _viv_sincosf(float deg,float *psin,float *pcos)
{
	const float pi = 3.14159265358979323846f;
	float rad = deg * (pi / 180.0f);
	float x2,sign_c = 1.0f;
	if (rad > pi * 0.5f) { rad = pi - rad; sign_c = -1.0f; }
	else if (rad < -pi * 0.5f) { rad = -pi - rad; sign_c = -1.0f; }
	x2 = rad * rad;
	*psin = rad * (1.0f - x2 * (1.0f/6.0f - x2 * (1.0f/120.0f - x2 * (1.0f/5040.0f - x2 * (1.0f/362880.0f - x2 / 39916800.0f)))));
	*pcos = sign_c * (1.0f - x2 * (0.5f - x2 * (1.0f/24.0f - x2 * (1.0f/720.0f - x2 * (1.0f/40320.0f - x2 / 3628800.0f)))));
}

void _viv_rotation_anim_paint(HDC dst_hdc,HDC src_hdc,int rx,int ry,int rw,int rh,int sw,int sh,int view_top,int wide,int high,COLORREF brush_color)
{
	RECT vp;
	XFORM xform;
	float angle_deg,sx,sy,s,c,cx,cy;
	int old_mode,old_stretch;
	if ((!_viv_background_hbrush) || (_viv_background_hbrush_color != brush_color))
	{
		if (_viv_background_hbrush) DeleteObject(_viv_background_hbrush);
		_viv_background_hbrush = CreateSolidBrush(brush_color);
		_viv_background_hbrush_color = brush_color;
	}
	SetRect(&vp,0,view_top,wide,view_top + high);
	if (_viv_background_hbrush) FillRect(dst_hdc,&vp,_viv_background_hbrush);
	if (rw <= 0 || rh <= 0 || sw <= 0 || sh <= 0 || wide <= 0 || high <= 0) return;
	_viv_rotation_anim_transform(&angle_deg,&sx,&sy);
	_viv_sincosf(angle_deg,&s,&c);
	SaveDC(dst_hdc);
	IntersectClipRect(dst_hdc,0,view_top,wide,view_top + high);
	// When zoomed past the viewport, snapshot the visible slice to a proxy
	// DIB first so GDI rotates O(viewport) pixels instead of rw x rh.
	if ((rw > wide * 2 || rh > high * 2 || rx < -wide || ry < -high) && wide > 0 && high > 0 && rw > 0 && rh > 0)
	{
		int ix0 = rx > 0 ? rx : 0;
		int iy0 = ry > 0 ? ry : 0;
		int ix1 = (rx + rw) < wide ? (rx + rw) : wide;
		int iy1 = (ry + rh) < high ? (ry + rh) : high;
		int pw = ix1 - ix0;
		int ph = iy1 - iy0;
		if (pw > 0 && ph > 0)
		{
			HDC proxy_dc = CreateCompatibleDC(dst_hdc);
			HBITMAP proxy_bmp = proxy_dc ? CreateCompatibleBitmap(dst_hdc,pw,ph) : NULL;
			if (proxy_dc && proxy_bmp)
			{
				HGDIOBJ old_bmp = SelectObject(proxy_dc,proxy_bmp);
				int src_x = (int)(((LONGLONG)(ix0 - rx) * sw) / rw);
				int src_y = (int)(((LONGLONG)(iy0 - ry) * sh) / rh);
				int src_w = (int)(((LONGLONG)pw * sw) / rw);
				int src_h = (int)(((LONGLONG)ph * sh) / rh);
				if (src_w < 1) src_w = 1;
				if (src_h < 1) src_h = 1;
				if (src_x < 0) src_x = 0;
				if (src_y < 0) src_y = 0;
				if (src_x + src_w > sw) src_w = sw - src_x;
				if (src_y + src_h > sh) src_h = sh - src_y;
				old_stretch = SetStretchBltMode(proxy_dc,COLORONCOLOR);
				StretchBlt(proxy_dc,0,0,pw,ph,src_hdc,src_x,src_y,src_w,src_h,SRCCOPY);
				SetStretchBltMode(proxy_dc,old_stretch);
				cx = (float)wide * 0.5f;
				cy = (float)view_top + (float)high * 0.5f;
				xform.eM11 = sx * c;
				xform.eM12 = sx * s;
				xform.eM21 = -sy * s;
				xform.eM22 = sy * c;
				xform.eDx = cx - cx * xform.eM11 - cy * xform.eM21;
				xform.eDy = cy - cx * xform.eM12 - cy * xform.eM22;
				old_mode = SetGraphicsMode(dst_hdc,GM_ADVANCED);
				SetWorldTransform(dst_hdc,&xform);
				BitBlt(dst_hdc,ix0,iy0 + view_top,pw,ph,proxy_dc,0,0,SRCCOPY);
				ModifyWorldTransform(dst_hdc,NULL,MWT_IDENTITY);
				SetGraphicsMode(dst_hdc,old_mode);
				SelectObject(proxy_dc,old_bmp);
			}
			if (proxy_bmp) DeleteObject(proxy_bmp);
			if (proxy_dc) DeleteDC(proxy_dc);
		}
		RestoreDC(dst_hdc,-1);
		return;
	}
	cx = (float)rx + (float)rw * 0.5f;
	cy = (float)(ry + view_top) + (float)rh * 0.5f;
	xform.eM11 = sx * c;
	xform.eM12 = sx * s;
	xform.eM21 = -sy * s;
	xform.eM22 = sy * c;
	xform.eDx = cx - cx * xform.eM11 - cy * xform.eM21;
	xform.eDy = cy - cx * xform.eM12 - cy * xform.eM22;
	old_mode = SetGraphicsMode(dst_hdc,GM_ADVANCED);
	SetWorldTransform(dst_hdc,&xform);
	old_stretch = SetStretchBltMode(dst_hdc,COLORONCOLOR);
	SetBrushOrgEx(dst_hdc,-rx,-ry - view_top,NULL);
	StretchBlt(dst_hdc,rx,ry + view_top,rw,rh,src_hdc,0,0,sw,sh,SRCCOPY);
	SetStretchBltMode(dst_hdc,old_stretch);
	ModifyWorldTransform(dst_hdc,NULL,MWT_IDENTITY);
	SetGraphicsMode(dst_hdc,old_mode);
	RestoreDC(dst_hdc,-1);
}

static void _viv_rotation_anim_begin(int orientation,int old_rw,int new_rh)
{
	float start_angle = 0.0f,start_sx = 1.0f,start_sy = 1.0f,start_scale = 1.0f;
	int swapped;
	if (!config_rotation_animation)
	{
		_viv_rotation_anim_stop();
		return;
	}
	swapped = orientation >= 5;
	if (!_viv_hwnd) return;
	switch (orientation)
	{
		case 2: start_sx = -1.0f; break;
		case 3: start_angle = -180.0f; break;
		case 4: start_sy = -1.0f; break;
		case 5: start_angle = -90.0f; start_sx = -1.0f; break;
		case 6: start_angle = -90.0f; break;
		case 7: start_angle = 90.0f; start_sx = -1.0f; break;
		case 8: start_angle = 90.0f; break;
		default: return;
	}
	if (swapped && old_rw > 0 && new_rh > 0)
		start_scale = (float)old_rw / (float)new_rh;
	_viv_rotation_anim_start_angle = start_angle;
	_viv_rotation_anim_start_sx = start_sx;
	_viv_rotation_anim_start_sy = start_sy;
	_viv_rotation_anim_start_scale = start_scale;
	_viv_rotation_anim_start_tick = GetTickCount();
	_viv_rotation_anim_on = 1;
	if (!SetTimer(_viv_hwnd,VIV_ID_ROTATION_ANIM_TIMER,15,NULL))
		_viv_rotation_anim_on = 0;
}

// The UI keeps the source frames alive until the worker stops reading them.
typedef struct
{
	HANDLE thread;
	HANDLE snapshot;
	HANDLE preview;
	_viv_frame_t *frames;
	BITMAP *bitmaps;
	HBITMAP *prepared;
	int count;
	int frame_position;
	int orientation;
	int release_frames;
	volatile LONG cancel;
	wchar_t original[STRING_SIZE];
} _viv_rotation_job_t;

static _viv_rotation_job_t *_viv_rotation_job;
static HANDLE _viv_rotation_source;
static HANDLE _viv_rotation_preview;
static int _viv_rotation_pending = 1; // EXIF orientation 1..8 (1 = identity).

// Compose EXIF orientations (1..8) via D4 signed permutation matrices.
static int _viv_orient_compose(int cur,int op)
{
	static const int m[9][4] = {
		{ 1, 0, 0, 1}, // 0 (unused)
		{ 1, 0, 0, 1}, // 1: identity
		{-1, 0, 0, 1}, // 2: flip H
		{-1, 0, 0,-1}, // 3: rotate 180
		{ 1, 0, 0,-1}, // 4: flip V
		{ 0, 1, 1, 0}, // 5: transpose
		{ 0,-1, 1, 0}, // 6: rotate 90 CW
		{ 0,-1,-1, 0}, // 7: transverse
		{ 0, 1,-1, 0}  // 8: rotate 270 CW (90 CCW)
	};
	int c00,c01,c10,c11,i;
	if (cur < 1 || cur > 8) cur = 1;
	if (op < 1 || op > 8) op = 1;
	c00 = m[op][0]*m[cur][0] + m[op][1]*m[cur][2];
	c01 = m[op][0]*m[cur][1] + m[op][1]*m[cur][3];
	c10 = m[op][2]*m[cur][0] + m[op][3]*m[cur][2];
	c11 = m[op][2]*m[cur][1] + m[op][3]*m[cur][3];
	for (i=1; i<=8; i++)
	{
		if (m[i][0] == c00 && m[i][1] == c01 && m[i][2] == c10 && m[i][3] == c11)
			return i;
	}
	return 1;
}

int _viv_rotation_active(void)
{
	return _viv_rotation_preview != NULL;
}

int _viv_rotation_busy(void)
{
	return (_viv_rotation_pending != 1) || (_viv_rotation_job && _viv_rotation_job->frames == _viv_slot_current.frames);
}

void _viv_rotation_clear(void)
{
	_viv_rotation_anim_stop();
	_viv_rotation_pending = 1;
	if (_viv_rotation_job && _viv_rotation_job->frames == _viv_slot_current.frames)
	{
		InterlockedExchange(&_viv_rotation_job->cancel,1);
		_viv_rotation_job->release_frames = 1;
		_viv_slot_current.frames = NULL;
		_viv_slot_current.frame_loaded_count = 0;
	}
	if (_viv_rotation_preview) CloseHandle(_viv_rotation_preview);
	if (_viv_rotation_source) CloseHandle(_viv_rotation_source);
	_viv_rotation_preview = NULL;
	_viv_rotation_source = NULL;
}

int _viv_rotation_ready(void)
{
	return *_viv_slot_current.fd.cFileName && !_viv_image_is_low_res && _viv_slot_current.frames &&
		_viv_slot_current.frame_count > 0 &&
		_viv_slot_current.frame_loaded_count == _viv_slot_current.frame_count &&
		_viv_frame_position >= 0 && _viv_frame_position < _viv_slot_current.frame_count;
}

static DWORD CALLBACK _viv_rotation_copy_progress(LARGE_INTEGER total,LARGE_INTEGER copied,
	LARGE_INTEGER stream_size,LARGE_INTEGER stream_copied,DWORD stream,DWORD reason,
	HANDLE source,HANDLE target,LPVOID context)
{
	return _viv_rotation_cancelled(context) ? PROGRESS_CANCEL : PROGRESS_CONTINUE;
}

static HANDLE _viv_rotation_copy_source(_viv_rotation_job_t *job,const wchar_t *directory)
{
	wchar_t path[MAX_PATH];
	HANDLE file = INVALID_HANDLE_VALUE;
	if (!GetTempFileNameW(directory,L"viv",0,path)) return NULL;
	if (CopyFileExW(job->original,path,_viv_rotation_copy_progress,(LPVOID)&job->cancel,NULL,0) &&
		SetFileAttributesW(path,FILE_ATTRIBUTE_TEMPORARY))
	{
		file = CreateFileW(path,DELETE,FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			NULL,OPEN_EXISTING,FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,NULL);
	}
	if (file == INVALID_HANDLE_VALUE)
	{
		SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL);
		DeleteFileW(path);
		return NULL;
	}
	return file;
}

static int _viv_rotation_write(HANDLE file,const void *data,DWORD size)
{
	DWORD size_written = 0;
	return WriteFile(file,data,size,&size_written,NULL) && size_written == size;
}

static HANDLE _viv_rotation_write_preview(HBITMAP bitmap,const wchar_t *directory,volatile LONG *cancel)
{
	BITMAP dib;
	BITMAPFILEHEADER file_header;
	BITMAPINFOHEADER info;
	HANDLE file;
	SIZE_T bytes,offset;
	wchar_t path[MAX_PATH];

	if (!GetObject(bitmap,sizeof(dib),&dib) || !dib.bmBits) return NULL;
	bytes = safe_size_mul((SIZE_T)dib.bmWidthBytes,(SIZE_T)dib.bmHeight);
	if (bytes > VIV_MAX_ROTATION_BYTES || _viv_rotation_cancelled(cancel) ||
		!GetTempFileNameW(directory,L"viv",0,path)) return NULL;
	file = CreateFileW(path,GENERIC_WRITE | DELETE,FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,NULL);
	if (file == INVALID_HANDLE_VALUE)
	{
		DeleteFileW(path);
		return NULL;
	}

	// Serialize the existing DIB bytes with a BMP header. Save As still
	// uses the user's chosen encoder and the committed display frame.
	os_zero_memory(&file_header,sizeof(file_header));
	os_zero_memory(&info,sizeof(info));
	file_header.bfType = 0x4d42;
	file_header.bfOffBits = sizeof(file_header) + sizeof(info);
	file_header.bfSize = file_header.bfOffBits + (DWORD)bytes;
	info.biSize = sizeof(info);
	info.biWidth = dib.bmWidth;
	info.biHeight = -dib.bmHeight;
	info.biPlanes = 1;
	info.biBitCount = dib.bmBitsPixel;
	info.biCompression = BI_RGB;
	info.biSizeImage = (DWORD)bytes;
	if (_viv_rotation_write(file,&file_header,sizeof(file_header)) && _viv_rotation_write(file,&info,sizeof(info)))
	{
		for (offset=0; offset<bytes;)
		{
			DWORD chunk = bytes - offset > 1024*1024 ? 1024*1024 : (DWORD)(bytes - offset);
			if (_viv_rotation_cancelled(cancel) || !_viv_rotation_write(file,(const BYTE *)dib.bmBits + offset,chunk))
				break;
			offset += chunk;
		}
		if (offset == bytes) return file;
	}
	CloseHandle(file);
	return NULL;
}

static DWORD WINAPI _viv_rotation_worker(void *param)
{
	_viv_rotation_job_t *job = param;
	wchar_t directory[MAX_PATH];
	DWORD length = GetTempPathW(MAX_PATH,directory);

	// GetTempFileName needs room for its generated name within MAX_PATH.
	if (!length || length >= MAX_PATH - 14 || _viv_rotation_cancelled(&job->cancel)) return 0;
	if (*job->original)
	{
		job->snapshot = _viv_rotation_copy_source(job,directory);
		if (!job->snapshot) return 0;
	}
	job->prepared = _viv_prepare_oriented_frames(job->bitmaps,job->count,job->orientation,&job->cancel);
	if (job->prepared)
		job->preview = _viv_rotation_write_preview(job->prepared[job->frame_position],directory,&job->cancel);
	return 0;
}

static void _viv_rotation_dispose(_viv_rotation_job_t *job)
{
	int i;
	if (job->thread) CloseHandle(job->thread);
	if (job->snapshot) CloseHandle(job->snapshot);
	if (job->preview) CloseHandle(job->preview);
	if (job->prepared)
	{
		for (i=0; i<job->count; i++) DeleteObject(job->prepared[i]);
		mem_free(job->prepared);
	}
	if (job->release_frames) _viv_clear_frames(job->frames,job->count);
	if (job->bitmaps) mem_free(job->bitmaps);
	mem_free(job);
}

static void _viv_rotation_commit(_viv_rotation_job_t *job)
{
	int i,old_rw = 0,old_rh = 0,new_rw = 0,new_rh = 0;
	_viv_get_render_size(&old_rw,&old_rh);

	if (_viv_rotation_preview) CloseHandle(_viv_rotation_preview);
	_viv_rotation_preview = job->preview;
	job->preview = NULL;

	_viv_hw_release_image();
	_viv_hw_render_fallback = 0;
	for (i=0; i<job->count; i++)
	{
		DeleteObject(job->frames[i].hbitmap);
		job->frames[i].hbitmap = job->prepared[i];
		if (job->frames[i].mipmap) _viv_mipmap_free(job->frames[i].mipmap);
		job->frames[i].mipmap = NULL;
	}
	mem_free(job->prepared);
	job->prepared = NULL;
	if (job->orientation >= 5)
	{
		int old_width = _viv_slot_current.image_wide;
		_viv_slot_current.image_wide = _viv_slot_current.image_high;
		_viv_slot_current.image_high = old_width;
	}
	_viv_view_set(_viv_view_x,_viv_view_y,1);
	_viv_get_render_size(&new_rw,&new_rh);
	_viv_update_src_pixel(1,0);
	_viv_toolbar_update_buttons();
	_viv_zoomui_update();
	_viv_rotation_anim_begin(job->orientation,old_rw,new_rh);
	InvalidateRect(_viv_hwnd,0,FALSE);
}

static void _viv_rotation_failed(void)
{
	wchar_t caption[STRING_SIZE],message[STRING_SIZE];
	string_copy_utf8_string(caption,localization_get_string(LOCALIZATION_ID_ROTATE_IMAGE_CAPTION));
	string_copy_utf8_string(message,localization_get_string(LOCALIZATION_ID_ROTATE_IMAGE_FAILED));
	viv_msgbox(_viv_hwnd,caption,message,MB_OK | MB_ICONERROR);
}

static int _viv_rotation_start(void)
{
	_viv_rotation_job_t *job = mem_try_alloc(sizeof(*job));
	int i;

	if (!job) return 0;
	os_zero_memory(job,sizeof(*job));
	job->frames = _viv_slot_current.frames;
	job->count = _viv_slot_current.frame_count;
	job->frame_position = _viv_frame_position;
	job->orientation = _viv_rotation_pending;
	job->bitmaps = mem_try_alloc(safe_size_mul((SIZE_T)job->count,sizeof(*job->bitmaps)));
	if (!job->bitmaps || !GdiFlush() ||
		(!_viv_rotation_source && !string_path_long(job->original,STRING_SIZE,_viv_slot_current.fd.cFileName)))
		goto fail;
	for (i=0; i<job->count; i++)
	{
		if (!GetObject(job->frames[i].hbitmap,sizeof(job->bitmaps[i]),&job->bitmaps[i])) goto fail;
	}

	if (!SetTimer(_viv_hwnd,VIV_ID_ROTATION_TIMER,25,NULL)) goto fail;
	job->thread = CreateThread(NULL,0,_viv_rotation_worker,job,0,NULL);
	if (!job->thread)
	{
		KillTimer(_viv_hwnd,VIV_ID_ROTATION_TIMER);
		goto fail;
	}
	_viv_rotation_job = job;
	return 1;

fail:
	_viv_rotation_dispose(job);
	return 0;
}

void _viv_rotation_poll(void)
{
	_viv_rotation_job_t *job = _viv_rotation_job;
	int failed = 0;

	if (!job || WaitForSingleObject(job->thread,0) != WAIT_OBJECT_0) return;
	_viv_rotation_job = NULL;
	KillTimer(_viv_hwnd,VIV_ID_ROTATION_TIMER);

	if (job->frames == _viv_slot_current.frames)
	{
		int requested = job->orientation == _viv_rotation_pending && !_viv_rotation_cancelled(&job->cancel);
		// Keep a completed copy for the committed angle or the next request.
		if (job->snapshot && (requested ? job->preview != NULL : _viv_rotation_pending != 1))
		{
			_viv_rotation_source = job->snapshot;
			job->snapshot = NULL;
		}
		if (requested)
		{
			_viv_rotation_pending = 1;
			if (job->preview) _viv_rotation_commit(job);
			else failed = 1;
		}
	}
	_viv_rotation_dispose(job);
	if (_viv_rotation_pending != 1 && (!_viv_rotation_ready() || !_viv_rotation_start()))
	{
		_viv_rotation_pending = 1;
		failed = 1;
	}
	_viv_status_update();
	if (failed) _viv_rotation_failed();
}

void _viv_rotation_shutdown(void)
{
	_viv_rotation_anim_stop();
	if (_viv_rotation_job)
	{
		// _viv_clear has cancelled the job and transferred its source.
		if (WaitForSingleObject(_viv_rotation_job->thread,10000) != WAIT_OBJECT_0)
		{
			debug_printf("rotation worker timeout\n");
			ExitProcess(1);
		}
		KillTimer(_viv_hwnd,VIV_ID_ROTATION_TIMER);
		_viv_rotation_dispose(_viv_rotation_job);
		_viv_rotation_job = NULL;
	}
}

static void _viv_edit_orient(int op)
{
	int was_busy = _viv_rotation_busy();
	if (!_viv_rotation_ready()) return;
	_viv_rotation_pending = _viv_orient_compose(_viv_rotation_pending,op);
	if (_viv_rotation_job)
	{
		if (_viv_rotation_job->orientation != _viv_rotation_pending)
			InterlockedExchange(&_viv_rotation_job->cancel,1);
	}
	else if (_viv_rotation_pending != 1 && !_viv_rotation_start())
	{
		_viv_rotation_pending = 1;
		_viv_rotation_failed();
		return;
	}
	if (!was_busy) _viv_status_update();
}

void _viv_edit_rotate(int counterclockwise)
{
	_viv_edit_orient(counterclockwise ? 8 : 6);
}

void _viv_edit_flip(int vertical)
{
	_viv_edit_orient(vertical ? 4 : 2);
}
