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
#ifndef VIV_ROTATION_H
#define VIV_ROTATION_H

void _viv_edit_rotate(int counterclockwise);
void _viv_edit_flip(int vertical);
int _viv_rotation_active(void);
int _viv_rotation_busy(void);
void _viv_rotation_poll(void);
void _viv_rotation_shutdown(void);
int _viv_rotation_ready(void);
void _viv_rotation_clear(void);
int _viv_rotation_anim_active(void);
void _viv_rotation_anim_tick(void);
void _viv_rotation_anim_transform(float *pangle_deg,float *psx,float *psy);
void _viv_sincosf(float deg,float *psin,float *pcos);
void _viv_rotation_anim_paint(HDC dst_hdc,HDC src_hdc,int rx,int ry,int rw,int rh,int sw,int sh,int view_top,int wide,int high,COLORREF brush_color);
void _viv_rotation_anim_stop(void);

#endif
