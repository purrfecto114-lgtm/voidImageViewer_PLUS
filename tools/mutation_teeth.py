#!/usr/bin/env python3
"""The mutation teeth table: every pin this round landed must bite.

Each row names one mutation - an exact source swap the round's own
guards must catch. the harness refuses to start until every suite it
names has run green on the unmutated tree (a suite that is already
red would name every tooth after itself: a killed run's resident
mutation, a broken environment - no verdict rides a broken meter,
the baseline answers before the first tooth is cut), then applies
the mutation, runs the suites the row names, expects a nonzero exit
(a red), restores the tree, and reports the percentage. the table is
deterministic: the same rows, the same order, the same verdicts -
"we caught it" is a number anyone can recompute, not a sentence in
a worklog.

Usage: python3 tools/mutation_teeth.py  (from the repository root)
The native regression suite requires a GCC/Clang-compatible host C compiler.
"""
import subprocess
import sys
import os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
os.chdir(ROOT)

# the full guard family: the baseline gate runs every suite in the
# vocabulary on the unmutated tree, and the rows below name their
# verdict suites from the same table (a red anywhere is a broken
# meter - the audit's scenario was the menu suite crashing on
# windows, but the refusal does not wait to learn which suite
# poisoned which rows).
SUITES = {
    "menu": ["python3", "tests/menu_structure_test.py"],
    "sim": ["python3", "tests/simulation_test.py"],
    "zoom": ["python3", "tests/zoom_math_test.py"],
    "byte": ["python3", "tests/byte_invariant_test.py"],
    "pixel": ["python3", "tests/pixel_golden_test.py"],
    "rc3": ["python3", "tests/rc3_regression_test.py"],
    "native": [sys.executable, "tests/native_regression_test.py", "--sanitize"],
    # the qoi decoder's behavioral gate: hostile streams against the real
    # production decode body (the round-151 teeth only had the menu
    # structure nails - a decoder that never ran was invisible to them).
    "qoi": [sys.executable, "tests/qoi_decode_test.py", "--sanitize"],
    "repair": [sys.executable, "tests/repair_regression_test.py"],
    "refine": [sys.executable, "tests/refine_regression_test.py"],
    "integ": [sys.executable, "tests/repair_integration_test.py"],
}

# (name, file, find, replace, suites-that-must-go-red)
MUTATIONS = [
    ("the toggle anchor regresses to the wrong pane",
     "src/viv_wndproc.c",
     "if ((item >= 0) && (item == _viv_status_frame_pane_index()))",
     "if ((item >= 0) && (item == (int)SendMessage(_viv_status_hwnd,SB_GETPARTS,0,0) - 2))",
     ["menu"]),

    ("the layout measures the opening text again (the 9-to-10 hitch)",
     "src/viv_chrome.c",
     "_viv_status_frame_text_at(reserve_buf,_viv_slot_current.frame_count);",
     "_viv_status_frame_text(reserve_buf);",
     ["sim"]),

    ("the paint-level frame guard comes off",
     "src/viv_wndproc.c",
     'frame_state_ok = (_viv_slot_current.frame_count) && (_viv_frame_state_guard("paint"));',
     "frame_state_ok = (_viv_slot_current.frame_count);",
     ["menu"]),

    ("the truncated wrap waits forever again",
     "src/viv_wndproc.c",
     "_viv_frame_looped = 1;\r\n\t\t\t\t\t\t\t\t\t_viv_frame_position = -1;",
     "_viv_frame_looped = 0;\r\n\t\t\t\t\t\t\t\t\t_viv_frame_position = -1;",
     ["menu"]),

    ("the delete pair loses its fourth element",
     "src/viv_view.c",
     "_viv_should_activate_preload_on_load = 0;\r\n\t\t\t\t_viv_slot_preload.fd.cFileName[0] = 0;",
     "_viv_should_activate_preload_on_load = 0;\r\n\t\t\t\t_viv_slot_preload.fd.cFileName[0] = 1;",
     ["menu"]),

    ("the strip stops answering the keyboard",
     "src/viv_toolbar.c",
     "case WM_KEYDOWN:",
     "case 0x0BAD:",
     ["menu"]),

    ("the overflow button has no width in a restored narrow window",
     "src/viv_toolbar.c",
     "_viv_toolbar_more_wide = target < _viv_toolbar_wide ? target : _viv_toolbar_wide;",
     "_viv_toolbar_more_wide = 0;",
     ["rc3"]),

    ("a cancelled decoder swallows the latest foreground request again",
     "src/viv_load.c",
     "!_VIV_LOAD_TERMINATED() && !_viv_load_image_next_fd && (string_compare",
     "(string_compare",
     ["rc3"]),

    ("the status file link is capped at half the width again",
     "src/viv_chrome.c",
     "if (widths[_VIV_STATUS_FILE] > avail_wide) widths[_VIV_STATUS_FILE] = avail_wide;",
     "if (widths[_VIV_STATUS_FILE] > avail_wide / 2) widths[_VIV_STATUS_FILE] = avail_wide / 2;",
     ["refine"]),

    ("the menu uses semibold again",
     "src/viv_chrome.c",
     "lf.lfWeight = FW_NORMAL;\r\n\t\t\t_viv_menu_font_handle",
     "lf.lfWeight = 600;\r\n\t\t\t_viv_menu_font_handle",
     ["refine"]),

    ("the rotation pixels run from the command again",
     "src/viv_rotation.c",
     "_viv_rotation_job = job;\r\n\treturn 1;",
     "_viv_rotation_job = job;\r\n\t_viv_rotation_worker(job);\r\n\treturn 1;",
     ["repair"]),

    ("the cache takes frames while rotation still reads them",
     "src/viv_load.c",
     "&& !_viv_rotation_active() && !_viv_rotation_busy() &&",
     "&& !_viv_rotation_active() &&",
     ["repair"]),

    ("the frame step pauses on a refused step again",
     "src/viv_anim.c",
     "// the pause rides the step that actually moved: refusing",
     "// the pause rides any step request: refusing",
     ["menu"]),

    ("the render comparison loses its 64-bit ceiling",
     "src/viv_render.c",
     "if ((high * (__int64)_viv_slot_current.image_wide) / _viv_slot_current.image_high < wide)",
     "if ((high * _viv_slot_current.image_wide) / _viv_slot_current.image_high < wide)",
     ["menu"]),

    ("the clipboard pair forgets its error leg again",
     "src/viv_view.c",
     "if (!SetClipboardData(CF_HDROP,hmem))\r\n\t\t\t\t\t{\r\n\t\t\t\t\t\tGlobalFree(hmem);",
     "if (!SetClipboardData(CF_HDROP,hmem))\r\n\t\t\t\t\t{\r\n\t\t\t\t\t\t;",
     ["menu"]),

       ("the truncation advance leaves the sentinel behind again",
     "src/viv_wndproc.c",
     "lands).\r\n\t\t\t\t\t\t\t\t\t\t_viv_frame_position = 0;\r\n\t\t\t\t\t\t\t\t\t\t_viv_next(0,1,0,0);",
     "lands).\r\n\t\t\t\t\t\t\t\t\t\t_viv_frame_position",
     ["menu"]),

    ("the options rename drops the saved binding again",
     "src/config.c",
     '(_config_icompare_ascii(key_buf,"file_settings_keys") == 0)',
     '(_config_icompare_ascii(key_buf,"file_settings_keys") == 1)',
     ["menu"]),

    ("the strip's tab leg goes missing again",
     "src/viv_toolbar.c",
     "case VK_TAB:",
     "case 0x0BAD:",
     ["menu"]),

    ("the zero-delay webp burns a core again",
     "src/webp.c",
     "iter.duration ? (DWORD)iter.duration : 100",
     "iter.duration ? (DWORD)iter.duration : 1",
     ["menu"]),

    ("the poison probe comes back (the slwa sense flip)",
     "src/zoomui.c",
     "if (!SetLayeredWindowAttributes(_zoomui_hwnd,0,_ZOOMUI_ALPHA_OPAQUE,LWA_ALPHA))",
     "if (SetLayeredWindowAttributes(_zoomui_hwnd,0,_ZOOMUI_ALPHA_OPAQUE,LWA_ALPHA))",
     ["menu"]),

    ("the refusal self-heal loses its bookkeeping snap",
     "src/zoomui.c",
     "_zoomui_layered_ok = 0;\r\n\t\t\t_zoomui_alpha = _ZOOMUI_ALPHA_OPAQUE;\r\n\t\t\t_zoomui_alpha_target = _ZOOMUI_ALPHA_OPAQUE;\r\n\t\t\t_zoomui_fade_tick = 0;",
     "_zoomui_layered_ok = 0;",
     ["menu"]),

    ("the touch digitizer turns the pill on again",
     "src/config.c",
     'ini_get_int(ini,(const utf8_t *)"show_zoom_controls",config_show_zoom_controls)',
     'ini_get_int(ini,(const utf8_t *)"show_zoom_controls",os_is_touch_available())',
     ["menu"]),

    ("the message box paints a re-derived rect again",
     "src/viv_msgbox.c",
     "text_rect = _viv_msgbox_text_rect;",
     "text_rect.bottom = rect.bottom - _viv_msgbox_dip(24 + 32 + 16);",
     ["menu"]),

    ("the registration index loses its value name",
     "src/viv_install.c",
     '_viv_set_registry_string(hkey,(const utf8_t *)"void Image Viewer",capabilities_wbuf);',
     '_viv_set_registry_string(hkey,(const utf8_t *)"voidImageViewer",capabilities_wbuf);',
     ["menu"]),

    ("the applications seat loses its icon (rc.7)",
     "src/viv_install.c",
     'string_cat_utf8(icon_wbuf,(const utf8_t *)",0");',
     'string_cat_utf8(icon_wbuf,(const utf8_t *)",1");',
     ["menu"]),

    ("the installer forgets the wic family (rc.7)",
     "src/viv_state.h",
     "#define _VIV_ASSOCIATION_COUNT\t19",
     "#define _VIV_ASSOCIATION_COUNT\t11",
     ["menu"]),

    ("an extension word falls off the nsis phase (rc.7)",
     "nsis/installer.nsi",
     'MUI_INSTALLOPTIONS_READ $R0 "InstallOptions2.ini" "Field 15" "State"',
     'MUI_INSTALLOPTIONS_READ $R0 "InstallOptions2.ini" "Field 99" "State"',
     ["menu"]),

    ("the options page loses its fields (rc.7)",
     "nsis/InstallOptions2.ini",
     "NumFields=24",
     "NumFields=14",
     ["menu"]),

    ("the wic note falls off the options page (rc.7)",
     "nsis/InstallOptions2.ini",
     "Text=AVIF / HEIF / JPEG-XR / DDS ride the system's WIC codecs",
     "Text=AVIF / HEIF / JPEG-XR / DDS ride the system's WIC codec",
     ["menu"]),

    ("a localization pair goes missing (rc.7)",
     "src/localization_en_us.h",
     '"AV1 Image", // LOCALIZATION_ID_ASSOCIATION_DESCRIPTION_AVIF',
     '"AV1 Image", // LOCALIZATION_ID_ASSOCIATION_DESCRIPTION_AVIFX',
     ["menu"]),

    ("the ctl capacity shrinks below the nineteen-box page (rc.7)",
     "src/viv_settings.c",
     "#define _VIV_SETTINGS_CTL_MAX 48",
     "#define _VIV_SETTINGS_CTL_MAX 40",
     ["menu"]),

    ("the ico icon stops being the file itself (rc.7)",
     "src/viv.c",
     '"%1",',
     '"%2",',
     ["menu"]),

    ("the dead digitizer probe returns (rc.7)",
     "src/os.h",
     "// vista+ regdeletekeyexw, resolved lazily (see os.c). returns 1 when the",
     "int os_is_touch_available(void);\n\n// vista+ regdeletekeyexw, resolved lazily (see os.c). returns 1 when the",
     ["menu"]),

    ("the hardware acceleration switch stops persisting",
     "src/viv_install.c",
     "\t\tconfig_renderer = _viv_gpu_preferred();",
     "\t\tconfig_renderer = CONFIG_RENDERER_GDI;",
     ["menu"]),

    ("the wm_command source gate opens for anyone",
     "src/viv_wndproc.c",
     "if ((lParam != 0) && (!zoomui_is_pill_hwnd((HWND)lParam)))",
     "if (0)",
     ["menu"]),

    ("the unmarked profile keeps the pill (the migration never runs)",
     "src/config.c",
     'if (ini_get_int(ini,(const utf8_t *)"layout_migration",0) == 0)',
     'if (ini_get_int(ini,(const utf8_t *)"layout_migration",1) == 0)',
     ["menu"]),

    ("the save forgets to stamp the marker (the reset rides every launch)",
     "src/config.c",
     '_config_write_int(h,"layout_migration",1);\r\n',
     '',
     ["menu"]),

    ("the first-frame settle loses its caption refresh (rc.6)",
     "src/viv_wndproc.c",
     "opened under the bare app name.\r\n\t\t\t\t\t\t\t_viv_update_title();",
     "opened under the bare app name.\r\n\t\t\t\t\t\t\t\t_viv_update_title_();",
     ["menu"]),

    ("the cache hit runs its chrome before the take again (rc.6)",
     "src/viv_load.c",
     "half the time.\r\n\t_viv_update_title();\r\n\t_viv_status_update();",
     "half the time.\r\n\t_viv_update_title_();\r\n\t_viv_status_update();",
     ["menu"]),

    ("the preload landing forgets the caption (rc.6)",
     "src/viv_load.c",
     "// screen).\r\n\t_viv_update_title();",
     "// screen).\r\n\t_viv_update_title_();",
     ["menu"]),

    ("the interpolation pair ignores the renderer again (rc.6)",
     "src/viv_settings.c",
     "return (config_renderer == CONFIG_RENDERER_GDI) ? 1 : 0;",
     "return (config_renderer == CONFIG_RENDERER_GDI) ? 1 : 1;",
     ["menu"]),

    ("the touch claim drops the single finger (rc.6)",
     "src/viv_settings.c",
     "gesture_configs[0].dwWant = _VIV_GC_PAN | _VIV_GC_PAN_SINGLE_VERT | _VIV_GC_PAN_INERTIA;",
     "gesture_configs[0].dwWant = _VIV_GC_PAN | _VIV_GC_PAN_INERTIA;",
     ["menu"]),

    ("the relay ignores the directory probe (rc.6)",
     "src/viv_install.c",
     "\t\t\t\trelay = 1;\r\n",
     "\t\t\t\t\trelay = 0;\r\n",
     ["menu"]),

    ("the refused elevation reads as success again (rc.6)",
     "src/viv.c",
     "return (install_ret == 2) ? 2 : 0;",
     "return (install_ret == 2) ? 0 : 0;",
     ["menu"]),

    ("the start menu forgets the per-user seat (rc.6)",
     "src/viv_install.c",
     "os_is_admin() ? CSIDL_COMMON_PROGRAMS : CSIDL_PROGRAMS",
     "os_is_admin() ? CSIDL_COMMON_PROGRAMS : CSIDL_COMMON_PROGRAMS",
     ["menu"]),

    ("the uninstall sweeps one seat again (rc.6)",
     "src/viv_install.c",
     "for(folderi=0;folderi<2;folderi++)",
     "for(folderi=0;folderi<1;folderi++)",
     ["menu"]),

    ("the alpha product narrows again (codeql #5)",
     "libwebp/src/dec/alpha_dec.c",
     "const size_t alpha_decoded_size = (size_t)dec->width * dec->height;",
     "const size_t alpha_decoded_size = dec->width * dec->height;",
     ["menu"]),

    ("the palette square narrows again (codeql #4)",
     "libwebp/src/utils/palette.c",
     "(size_t)num_colors * num_colors",
     "(num_colors * num_colors)",
     ["menu"]),

    ("the quantizer scratch narrows again (codeql #3)",
     "libwebp/src/utils/quant_levels_dec_utils.c",
     "(R + 1) * (size_t)width * sizeof(*p->start)",
     "(R + 1) * width * sizeof(*p->start)",
     ["menu"]),

    ("the frame f_info product narrows again (codeql #2)",
     "libwebp/src/dec/frame_dec.c",
     "(size_t)mb_w * (dec->mt_method > 0 ? 2 : 1) * sizeof(VP8FInfo)",
     "mb_w * (dec->mt_method > 0 ? 2 : 1) * sizeof(VP8FInfo)",
     ["menu"]),

    ("the frame mb_data product narrows again (codeql #1)",
     "libwebp/src/dec/frame_dec.c",
     "(dec->mt_method == 2 ? 2 : 1) * (size_t)mb_w * sizeof(*dec->mb_data)",
     "(dec->mt_method == 2 ? 2 : 1) * mb_w * sizeof(*dec->mb_data)",
     ["menu"]),

    ("the un-relayed second stage raises uac again (rc.6)",
     "src/viv_install.c",
     'string_cat_utf8(install_options,(const utf8_t *)" /isrunas");',
     'string_cat_utf8(install_options,(const utf8_t *)" /isrunasX");',
     ["menu"]),

   ("the options relay trusts the caller's word again (rc.11)",
     "src/viv_install.c",
     "if (string_icompare_lowercase_ascii(word_body,allowed[i]) == 0)",
     "if (string_icompare_lowercase_ascii(word_body,allowed[i]) != 0)",
     ["menu"]),

    ("the locked-elsewhere probe spells the class mixed-case again (rc.11)",
     "src/viv_install.c",
     's = "voidimageviewer.";',
     's = "voidImageViewer.";',
     ["menu"]),

    ("the debug allocation adds unwrapped again (rc.11)",
     "src/mem.c",
     "alloc_size = safe_size_add(safe_size_add(sizeof(mem_debug_t),size),safe_size_mul_sizeof_pointer(MEM_MAGIC_SIZE));",
     "alloc_size = sizeof(mem_debug_t) + size + (sizeof(void *) * MEM_MAGIC_SIZE);",
     ["menu"]),

    ("the copydata stride answers the raw length again (rc.11)",
     "src/viv.c",
     "d += ((command_line_length + 1) * sizeof(wchar_t));",
     "d += ((string_get_length(command_line) + 1) * sizeof(wchar_t));",
     ["menu"]),

    ("the zeroing sister narrows to int again (rc.11)",
     "src/os.c",
     "void os_zero_memory(void *data,SIZE_T size)",
     "void os_zero_memory(void *data,int size)",
     ["menu"]),

    ("the pill's dib zero narrows again (rc.11)",
     "src/zoomui.c",
     "((SIZE_T)_zoomui_dib_wide * 4) * (SIZE_T)_zoomui_dib_high",
     "(_zoomui_dib_wide * 4) * _zoomui_dib_high",
     ["menu"]),

    ("the webp frame-delay zero takes the int cast again (rc.11)",
     "src/webp.c",
     "os_zero_memory(frame_delays,frame_delay_bytes);",
     "os_zero_memory(frame_delays,(int)frame_delay_bytes);",
     ["menu"]),

    ("the main window drops the capture hand-off again (rc.11)",
     "src/viv_wndproc.c",
     "case WM_CAPTURECHANGED:\r\n\t\t\treturn _viv_on_wm_capturechanged(hwnd,msg,wParam,lParam);",
     "case 0x0200:\r\n\t\t\treturn _viv_on_wm_capturechanged(hwnd,msg,wParam,lParam);",
     ["menu"]),

    ("the slideshow flag rises on a dead timer again (rc.11)",
     "src/viv_view.c",
     "if (SetTimer(_viv_hwnd,VIV_ID_SLIDESHOW_TIMER,config_slideshow_rate,0))",
     "if (SetTimer(_viv_hwnd,VIV_ID_SLIDESHOW_TIMER,config_slideshow_rate,0),1)",
     ["menu"]),

    ("the shuffle close shifts bytes again (rc.11)",
     "src/viv_playlist.c",
     "(_viv_playlist_count - (index + 1)) * sizeof(_viv_playlist_t *)",
     "(_viv_playlist_count - (index + 1))",
     ["menu"]),

    ("the last-file buffer shrinks to max_path again (rc.11)",
     "src/config.c",
     "wchar_t config_last_file[STRING_SIZE] = {0};",
     "wchar_t config_last_file[MAX_PATH] = {0};",
     ["menu"]),

    ("the init canvas refusal answers the generic one again (rc.11)",
     "src/viv.c",
     "if (init_ret == -6)\r\n\t{\r\n\t\treturn 6;\r\n\t}",
     "if (init_ret == -6)\r\n\t{\r\n\t\treturn 1;\r\n\t}",
     ["menu"]),

    ("the export probe forgets the install namespace again (rc.11)",
     "src/viv_export.c",
     "if (install_word_seen && _viv_export_mode)",
     "if (install_word_seen && 0)",
     ["menu"]),

    ("the timer stop drops the completion event again (rc.12)",
     "src/viv_anim.c",
     "os_DeleteTimerQueueTimer(NULL,_viv_timer_queue_timer_handle,INVALID_HANDLE_VALUE);",
     "os_DeleteTimerQueueTimer(NULL,_viv_timer_queue_timer_handle,NULL);",
     ["menu"]),

    ("the config temp name loses its process id again (rc.12)",
     "src/config.c",
     "string_format_number(pid_wbuf,GetCurrentProcessId());\r\n"
     "\t\tstring_cat(tempname,pid_wbuf);\r\n"
     "\t}\r\n\r\n"
     "\th = CreateFile(tempname,GENERIC_WRITE,FILE_SHARE_READ,0,",
     "string_format_number(pid_wbuf,4);\r\n"
     "\t\tstring_cat(tempname,pid_wbuf);\r\n"
     "\t}\r\n\r\n"
     "\th = CreateFile(tempname,GENERIC_WRITE,FILE_SHARE_READ,0,",
     ["menu"]),

    ("the config temp create truncates again (rc.12)",
     "src/config.c",
     "0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);\r\n\r\n\tif (h == INVALID_HANDLE_VALUE)",
     "0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);\r\n\r\n\tif (h == INVALID_HANDLE_VALUE)",
     ["menu"]),

    ("the bmp header sum rides raw arithmetic again (rc.12)",
     "src/viv_load.c",
     "safe_size_add(safe_size_add(safe_size_add((SIZE_T)bih->biSize,(SIZE_T)mask_size),safe_size_mul((SIZE_T)color_count,4)),pixels_size)",
     "safe_size_add((SIZE_T)bih->biSize + (SIZE_T)mask_size + (SIZE_T)color_count * 4,pixels_size)",
     ["menu"]),

    ("the install probe truncates again (rc.12)",
     "src/viv_install.c",
     "file = CreateFileW(probe_path,GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,0);\r\n\r\n\tif (file == INVALID_HANDLE_VALUE)",
     "file = CreateFileW(probe_path,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,0);\r\n\r\n\tif (file == INVALID_HANDLE_VALUE)",
     ["menu"]),

    ("the help url launch stops naming its refusals again (rc.12)",
     "src/viv_view.c",
     "(INT_PTR)ShellExecuteA(_viv_hwnd,NULL,url,NULL,NULL,SW_SHOWNORMAL) <= 32",
     "(INT_PTR)ShellExecuteA(_viv_hwnd,NULL,url,NULL,NULL,SW_SHOWNORMAL) > 32",
     ["menu"]),

    ("the help url contract loses its prefix check again (rc.12)",
     "src/viv_view.c",
     "memcmp(url,\"https://\",8) == 0",
     "memcmp(url,\"https://\",8) != 0",
     ["menu"]),

    ("the zoom snap loses its tolerance gate again (round-148)",
     "src/viv_render.c",
     "if ((snapped >= 20) && (snapped - percent <= 2) && (percent - snapped <= 2))",
     "if ((snapped >= 20) && (snapped - percent <= 2) && (percent - snapped <= 20))",
     ["zoom"]),

    ("the zoom snap stops snapping again (round-148)",
     "src/viv_render.c",
     "snapped = ((percent + 5) / 10) * 10;",
     "snapped = percent;",
     ["zoom"]),

    ("the hit test loses its viewport band again (round-148)",
     "src/viv_settings.c",
     "if ((y < viewport_top) || (y >= viewport_bottom))",
     "if (0)",
     ["menu"]),

    ("the edge band shadows the scrollbar strip again (round-148)",
     "src/viv_settings.c",
     "if ((pt->x >= track.left) && (pt->x < track.right) && (pt->y >= track.top) && (pt->y < track.bottom))\r\n\t\t{\r\n\t\t\treturn 0;",
     "if ((pt->x >= track.left) && (pt->x < track.right) && (pt->y >= track.top) && (pt->y < track.bottom))\r\n\t\t{\r\n\t\t\treturn HTBOTTOM;",
     ["menu"]),

    ("the canonical table misspells the jpg family again (round-148)",
     "src/viv_install.c",
     "static const char *canonical_classes[] = {\"bmpfile\",\"jpegfile\",\"jpegfile\"};",
     "static const char *canonical_classes[] = {\"bmpfile\",\"jpgfile\",\"jpgfile\"};",
     ["menu"]),

    ("the force flag stops gating the foreign guard again (round-148)",
     "src/viv_install.c",
     "if ((!force) && (_viv_is_foreign_association(association,class_name)))",
     "if (_viv_is_foreign_association(association,class_name))",
     ["menu"]),

    ("the temps sweep loses its pattern again (round-148)",
     "src/viv_install.c",
     "voidImageViewer.ini*.tmp",
     "voidImageViewer.ini*.",
     ["menu"]),

    ("the silent word loses its keep answer again (round-148)",
     "src/viv_install.c",
     "uninstall_keep_settings = 1;",
     "uninstall_keep_settings = 0;",
     ["menu"]),

    ("the userchoice delete forgets whose it is again (round-148)",
     "src/viv_install.c",
     "is_ours = string_compare(lower_wbuf,lower_class) == 0;",
     "is_ours = 1;",
     ["menu"]),

    ("the settings ask stops asking again (round-148)",
     "src/viv_install.c",
     "if (viv_msgbox(0,caption_wbuf,message_wbuf,MB_YESNO|MB_ICONQUESTION) == IDNO)",
     "if (0)",
     ["menu"]),

    ("the uninstall sweep mints keys again (round-148)",
     "src/viv_install.c",
     "if (RegOpenKeyExW(HKEY_CURRENT_USER,key,0,KEY_QUERY_VALUE|KEY_SET_VALUE,&hkey) == ERROR_SUCCESS)\r\n\t{\r\n\t\twchar_t wbuf[STRING_SIZE];",
     "if (RegCreateKeyExW(HKEY_CURRENT_USER,key,0,0,0,KEY_QUERY_VALUE|KEY_SET_VALUE,0,&hkey,0) == ERROR_SUCCESS)\r\n\t{\r\n\t\twchar_t wbuf[STRING_SIZE];",
     ["menu"]),

    ("the trailing pad leaves the lattice again (round-149)",
     "src/viv_settings.c",
     "_viv_settings_scroll_max = _viv_settings_scroll_lattice(_viv_settings_scroll_max,1);",
     "_viv_settings_scroll_lattice(_viv_settings_scroll_max,0);",
     ["menu"]),

    ("the resting stop never snaps again (round-149)",
     "src/viv_settings.c",
     "if ((_viv_settings_scroll_max > 0) && (!_viv_settings_scroll_drag) && (!_viv_settings_touch_have))",
     "if ((_viv_settings_scroll_max > 0) && (!_viv_settings_scroll_drag) && (!_viv_settings_touch_have) && (0))",
     ["menu"]),

    ("the installer's wizard goes back to the silent guard (round-149)",
     "src/viv_install.c",
     "_viv_association_icon_locations[i],1);",
     "_viv_association_icon_locations[i],0);",
     ["menu"]),

    ("the redundant-shadow compare goes blind again (round-149)",
     "src/viv_install.c",
     "string_compare(local_wbuf,hklm_wbuf) == 0",
     "string_compare(local_wbuf,local_wbuf) == 0",
     ["menu"]),

    ("the hardware switch forgets the probe again (round-149)",
     "src/viv_settings.c",
     "return (_viv_gpu_preferred() != CONFIG_RENDERER_GDI) ? 1 : 0;",
     "return 1;",
     ["menu"]),

    ("the instruction row goes mute again (round-149)",
     "src/viv_settings.c",
     "string_copy_utf8_string(wbuf,localization_get_string(LOCALIZATION_ID_SETTINGS_SHORTCUTS_HINT_IDLE));",
     "wbuf[0] = 0;",
     ["menu"]),

    ("a fresh add stops selecting itself again (round-149)",
     "src/viv_settings.c",
     "_viv_settings_key_index = _viv_settings_key_count() - 1;",
     "_viv_settings_key_index = -1;",
     ["menu"]),

    ("the caption loses its word break again (round-149)",
     "src/viv_settings.c",
     "DrawTextW(mem,locked_wbuf,-1,&ctl->rect,DT_WORDBREAK | DT_HIDEPREFIX);",
     "DrawTextW(mem,locked_wbuf,-1,&ctl->rect,DT_WORDBREAK | DT_END_ELLIPSIS);",
     ["menu"]),

    ("the legacy run value stays behind again (round-149)",
     "src/viv_install.c",
     'RegDeleteValueW(run_hkey,L"voidImageViewerPLUS");',
     'if (0) RegDeleteValueW(run_hkey,L"voidImageViewerPLUS");',
     ["menu"]),

    ("the menu radio forgets the machine's answer again (round-149)",
     "src/viv_menu.c",
     "EnableMenuItem(hmenu,VIV_ID_VIEW_RENDERER_D3D9,_viv_gpu_renderer_available(CONFIG_RENDERER_D3D9) ? MF_ENABLED : MF_GRAYED);",
     "EnableMenuItem(hmenu,VIV_ID_VIEW_RENDERER_D3D9,MF_ENABLED);",
     ["menu"]),

    ("the arm64 installer loses its target machine (round-151)",
     "nsis/installer.nsi",
     '!define TARGETMACHINE "arm64"',
     '!define TARGETMACHINE "arm64 "',
     ["menu"]),

    ("the arm64 payload flag retires from the 64-bit pair (round-151)",
     "nsis/installer.nsi",
     "        !define VIV_64BIT_PAYLOAD\n        InstallDir \"$PROGRAMFILES64\\voidImageViewer\"\n\n!else ifdef x64",
     "        InstallDir \"$PROGRAMFILES64\\voidImageViewer\"\n\n!else ifdef x64",
     ["menu"]),

    ("the arm64 os check accepts any machine again (round-151)",
     "nsis/installer.nsi",
     "${IfNot} ${IsNativeARM64}",
     "${IfNot} ${IsNativeAMD64}",
     ["menu"]),

    ("the arch gate falls back to the emulation view again (round-151)",
     "nsis/installer.nsi",
     "${IfNot} ${IsNativeAMD64}",
     "${IfNot} ${RunningX64}",
     ["menu"]),

    ("the pipeline forgets the arm64 configuration (round-151)",
     ".github/workflows/release.yml",
     "/p:Platform=ARM64 ",
     "/p:Platform=Win32 ",
     ["menu"]),

    ("the pipeline drops the arm64 installer build (round-151)",
     ".github/workflows/release.yml",
     "'-Darm64' nsis\\installer.nsi",
     "nsis\\installer.nsi",
     ["menu"]),

    ("the animation tick repaints the whole window again (round-151)",
     "src/viv_wndproc.c",
     "_viv_invalidate_frame_rect(hwnd);",
     "InvalidateRect(hwnd,0,FALSE);",
     ["menu"]),

    ("the mat fill ignores the update region again (round-151)",
     "src/viv_wndproc.c",
     "SelectClipRgn(paint_hdc,update_hrgn);",
     ";",
     ["menu"]),

    ("the minimize stops nothing again (round-151)",
     "src/viv_anim.c",
     "KillTimer(hwnd,VIV_ID_SLIDESHOW_TIMER);",
     ";",
     ["menu"]),

    ("the qoi cancel goes blind again (round-151)",
     "src/qoi.c",
     "if (_VIV_LOAD_TERMINATED())",
     "if (0)",
     ["menu", "qoi"]),

    ("the qoi alpha scan rides the buffer again (round-151)",
     "src/qoi.c",
     "if (d[3] != 255)",
     "if (0)",
     ["menu", "qoi"]),

    ("the qoi rgb chunk drops its tail bound",
     "src/qoi.c",
     "if ((chunks_end - p) < 3)",
     "if (0)",
     ["qoi"]),

    ("the qoi run loses its canvas bound (the 62-pixel walk)",
     "src/qoi.c",
     "while ((decode_ok) && (d < d_end))",
     "while ((decode_ok) && (d < d_end + 4))",
     ["qoi"]),

    ("the qoi end marker check comes off",
     "src/qoi.c",
     "decode_ok = (memcmp(chunks_end,_qoi_end_marker,8) == 0);",
     "decode_ok = 1;",
     ["qoi"]),

    ("the qoi channels gate comes off",
     "src/qoi.c",
     "if (((channels == 3) || (channels == 4)) && (colorspace <= 1) && (wide) && (high))",
     "if (1)",
     ["qoi"]),

    ("the webp blend pays the opaque math again (round-151)",
     "src/viv_anim.c",
     "if (a == 255)",
     "if (0)",
     ["menu"]),

    ("the settings wheel truncates sub-notch deltas again (round-151)",
     "src/viv_settings.c",
     "delta = (delta < 0 ? -delta : delta) + (WHEEL_DELTA / 2);",
     "delta = 0;",
     ["menu"]),

    ("the grid arrows walk sideways again (round-151)",
     "src/viv_settings.c",
     "grid_index = _viv_settings_focus + ((vk == VK_DOWN) ? _VIV_SETTINGS_CHECK_COLS : -_VIV_SETTINGS_CHECK_COLS);",
     "grid_index = -1;",
     ["menu"]),

    ("the custom rate accepts its garbage again (round-151)",
     "src/viv_dialogs.c",
     "if ((!translated) || (rate == 0))",
     "if (0)",
     ["menu"]),

    ("the usage box loses the wic family again (round-151)",
     "src/viv_dialogs.c",
     "/<bmp|gif|ico|jpeg|jpg|png|tif|tiff|webp|emf|wmf|avif|dds|hdp|heic|heif|jxr|qoi|wdp>",
     "/<bmp|gif|ico|jpeg|jpg|png|tif|tiff|webp|emf|wmf>",
     ["menu"]),

    ("the zoom seat leaves the command table (round-151)",
     "src/viv.c",
     "{LOCALIZATION_ID_ZOOM_SET,MF_STRING,_VIV_MENU_VIEW_ZOOM,VIV_ID_VIEW_ZOOM_SET},",
     "",
     ["menu"]),
    ("a short source ladder cannot reach the documented zoom cap",
     "src/viv_state.h",
     "#define _VIV_ZOOM_MAX 1024 ",
     "#define _VIV_ZOOM_MAX 64 ",
     ["zoom"]),

    ("MRU load accepts duplicate paths again",
     "src/config.c",
     "if (j == config_recent_file_count)",
     "if (1)",
     ["native"]),

    ("MRU rename keeps a stale target collision again",
     "src/viv_recent.c",
     "if ((j != i) && (_viv_icompare_filename(config_recent_files[j],entry) == 0))",
     "if (0)",
     ["native"]),

    ("debug snapshot copies through a failed heap allocation again",
     "src/mem.c",
     "if (!new_md)",
     "if (0)",
     ["native"]),

    # retired (rc.9): the pinch-floor mutation removed the gf_begin reset of
    # the accumulated gesture ratio, and the full battery answered green on
    # rc.7 and rc.8 alike - the rc.6 touch round now resets dist and ratio
    # together at six sites, so that single reset no longer carries the
    # behavior, and no runner can drive a two-finger pinch to re-arm the
    # row. a row that can never bite again answers as a red nightly, not
    # as a guard; the gesture-reset web itself stays under the suites.
    ("gesture begin leaves the promoted drag active again",
     "src/viv_view.c",
     "\t\t\t\t_viv_doing_cancel();",
     "\t\t\t\t/* drag cancellation removed */",
     ["native"]),

    ("1:1 mapping charges its first zoom step twice again",
     "src/viv_view.c",
     "_viv_zoom_pos = lo;\r\n\t\t\tsteps--;",
     "_viv_zoom_pos = lo;",
     ["native"]),

    ("1:1 enlargement skips the below-fit ladder again",
     "src/viv_view.c",
     "lo = _viv_zoom_pos_floor();",
     "lo = 0;",
     ["native"]),

    ("1:1 mapping ignores the long axis of a thin image again",
     "src/viv_view.c",
     "use_width = (old_rw >= old_rh);",
     "use_width = 1;",
     ["native"]),

    ("a mode change at the same stored position skips redraw again",
     "src/viv_view.c",
     "if (old_1to1 || (_viv_zoom_pos != old_zoom_pos))",
     "if (_viv_zoom_pos != old_zoom_pos)",
     ["native"]),

    ("zero wheel input falls through to an action again",
     "src/viv_view.c",
     "void _viv_do_mousewheel_action(int action,int delta,int x,int y)\r\n{\r\n\tif (!delta)",
     "void _viv_do_mousewheel_action(int action,int delta,int x,int y)\r\n{\r\n\tif (0)",
     ["native"]),

    ("invalid zoom begin keeps a stale distance again",
     "src/viv_view.c",
     "_viv_gesture_zoom_dist = (dist >= min_dist) ? dist : 0;",
     "_viv_gesture_zoom_dist = dist;",
     ["native"]),

    ("pen double clicks use the touch action again",
     "src/viv_view.c",
     "(GetMessageExtraInfo() & 0xFFFFFF80) == 0xFF515780",
     "(GetMessageExtraInfo() & 0xFFFFFF00) == 0xFF515700",
     ["native"]),

    ("high-resolution wheel messages lose their fractional steps again",
     "src/viv_view.c",
     "remainder = (int)(steps % 120);",
     "remainder = 0;",
     ["native"]),

    ("a missing 1:1 direction candidate reverses the zoom again",
     "src/viv_view.c",
     "if (((steps > 0) && (lo > pos_max)) || ((steps < 0) && (lo == _viv_zoom_pos_floor())))",
     "if (0)",
     ["native"]),

    ("the crlf line-end branch stops restarting the walk again (rc.2)",
     "src/ini.c",
     "// the same restart on a crlf line.\r\n\t\t\t\t\t\t\t\t\tgoto next_line;",
     "// the same restart on a crlf line.\r\n\t\t\t\t\t\t\t\t\t;",
     ["native"]),

    ("the lost device loses its reset road again",
     "src/hwd3d.c",
     "itself - recover now or the session wedges into the gdi\r\n"
     "\t\t// fallback with a full-size texture churn on every paint.\r\n"
     "\t\t_viv_d3d_attempt_reset();\r\n"
     "\t\t_viv_render_trace(CONFIG_RENDERER_D3D9,\"clear\",E_FAIL);\r\n"
     "\r\n"
     "\t\treturn 0;",
     "itself - recover now or the session wedges into the gdi\r\n"
     "\t\t// fallback with a full-size texture churn on every paint.\r\n"
     "\t\t_viv_render_trace(CONFIG_RENDERER_D3D9,\"clear\",E_FAIL);\r\n"
     "\r\n"     "\t\treturn 0;",
     ["repair"]),

    ("the scene refusal loses its reset road again",
     "src/hwd3d.c",
     "// a scene that could not run is the same lost-device news.\r\n"
     "\t\t_viv_d3d_attempt_reset();\r\n"
     "\t\t_viv_render_trace(CONFIG_RENDERER_D3D9,\"scene\",E_FAIL);\r\n"
     "\r\n"
     "\t\treturn 0;",
     "// a scene that could not run is the same lost-device news.\r\n"
     "\t\t_viv_render_trace(CONFIG_RENDERER_D3D9,\"scene\",E_FAIL);\r\n"
     "\r\n"     "\t\treturn 0;",
     ["repair"]),

    ("the msgbox face loop reads past the caller's array again",
     "src/viv_msgbox.c",
     "_viv_msgbox_labels[i] = ((label_count > i) && labels) ? labels[i] : 0;",
     "_viv_msgbox_labels[i] = (label_count && labels) ? labels[i] : 0;",
     ["menu"]),

    ("the lowercase terminator writes past its buffer again",
     "src/viv_install.c",
     "for(i=0;(choice_wbuf[i]) && (i < (STRING_SIZE - 1));i++)",
     "for(i=0;(choice_wbuf[i]) && (i < STRING_SIZE);i++)",
     ["menu"]),

    ("the registry reader drops the terminator contract",
     "src/viv_install.c",
     "wbuf[data_wchars] = 0;",
     "wbuf[data_wchars + 1] = 0;",
     ["menu"]),

    ("the title's failure line dies with its block again",
     "src/viv_chrome.c",
     "wchar_t failure_buf[STRING_SIZE];\r\n\r\n\twindow_title[0] = 0;",
     "window_title[0] = 0;",
     ["menu"]),

    ("the picker's fallback text dies with its block again",
     "src/viv_settings.c",
     "wchar_t text_wbuf[STRING_SIZE];\r\n\tPOINT pt;",
     "POINT pt;",
     ["menu"]),

    ("the mirror walks its failures again",
     "src/os.c",
     "\tif (!region_size)\r\n\t{",
     "\tif (0)\r\n\t{",
     ["menu"]),

    ("the recent row alloc's index rides the command slot again (round 154)",
     "src/viv_recent.c",
     "_viv_menu_row_alloc(_VIV_MENU_POOL_RECENT,_VIV_MENU_DRAW_RECENT,i,0,i);",
     "_viv_menu_row_alloc(_VIV_MENU_POOL_RECENT,_VIV_MENU_DRAW_RECENT,i,0,0);",
     ["menu"]),

    ("the queue popup loses its badge anchor (round 155)",
     "src/viv_chrome.c",
     "_viv_queue_toggle_at(_viv_status_hwnd,&idx_rc);",
     "_viv_queue_toggle();",
     ["menu"]),

    ("the flip pair stops composing the orientation (round 155)",
     "src/viv_rotation.c",
     "_viv_rotation_pending = _viv_orient_compose(_viv_rotation_pending,op);",
     "_viv_rotation_pending = 1;",
     ["menu"]),
]

def run_suite(key):
    try:
        r = subprocess.run(SUITES[key], capture_output=True, text=True,
                           timeout=300)
        return r.returncode
    except subprocess.TimeoutExpired:
        # a suite that wedges past five minutes is not a verdict; the
        # conventional timeout exit answers for it (nonzero, and named).
        print("TIMEOUT %s (over 300s)" % SUITES[key][1])
        return 124
    except OSError as e:
        # a suite that cannot even spawn (a missing interpreter on
        # windows, a drifted path) is the same class of broken meter:
        # named and nonzero, never a traceback that hides the verdict.
        print("SPAWN-FAILURE %s (%s)" % (SUITES[key][1], e))
        return 127


def main():
    # the baseline gate: the audit's finding (and this session's own
    # incident - a killed run left its resident mutation in the tree,
    # and the next run read the poisoned reds as forty-six catches)
    # closed at the source. every suite in the vocabulary runs on
    # the unmutated tree first; anything already red is a broken meter,
    # and the run refuses to start rather than minting caught coins.
    baseline = {k: run_suite(k) for k in SUITES}
    red = sorted(k for k, rc in baseline.items() if rc != 0)
    if red:
        print("BROKEN BASELINE: %s already red on the unmutated tree"
              " (%s) - fix the suite or the tree before asking the"
              " teeth to bite" % (",".join(red),
                                  {k: baseline[k] for k in red}))
        return 1
    caught = 0
    escaped = []
    for name, path, find, replace, suites in MUTATIONS:
        with open(path, "rb") as f:
            original = f.read()
        src = original.decode("latin-1")
        if src.count(find) != 1:
            print("SKIP (anchor drifted): %s" % name)
            escaped.append(name)
            continue
        with open(path, "wb") as f:
            f.write(src.replace(find, replace).encode("latin-1"))
        try:
            # a control-c between the write and the restore must
            # not leave the tree mutated behind it (the sweep's
            # own bookkeeping finding, applied to the tool itself).
            reds = {k: run_suite(k) for k in suites}
        finally:
            with open(path, "wb") as f:
                f.write(original)
        if all(rc != 0 for rc in reds.values()):
            caught += 1
            print("CAUGHT  %s  (red in %s)" % (name, ",".join(suites)))
        else:
            escaped.append(name)
            print("ESCAPED %s  (exit codes %s)" % (name, reds))
    total = len(MUTATIONS)
    pct = (100 * caught) // total if total else 100
    print()
    print("teeth: %d/%d CAUGHT (%d%%)" % (caught, total, pct))
    if escaped:
        print("escaped rows: %s" % escaped)
    return 0 if not escaped else 1


if __name__ == "__main__":
    sys.exit(main())
