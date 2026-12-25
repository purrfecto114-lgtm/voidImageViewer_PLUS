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
// viv_queue.h - popup image queue list anchored to the status bar xx/xx badge.
#ifndef VIV_QUEUE_H
#define VIV_QUEUE_H

#include "viv.h"

#define VIV_QUEUE_POPUP_WIDTH  288
#define VIV_QUEUE_POPUP_HEIGHT 380

void _viv_queue_create(HWND parent);
void _viv_queue_destroy(void);
void _viv_queue_show(int show);
void _viv_queue_sync_current(void);
void _viv_queue_invalidate_list(void);
void _viv_queue_theme_changed(void);
void _viv_queue_toggle(void);
void _viv_queue_toggle_at(HWND anchor_hwnd,const RECT *anchor_rect);
void _viv_queue_hide(void);
int _viv_queue_is_visible(void);
int _viv_queue_get_position(int *out_index,int *out_total);

#endif
