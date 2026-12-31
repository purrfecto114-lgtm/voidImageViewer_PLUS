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
// fixed sized wchar string functions

#include "viv.h"

static const utf8_t *_string_get_utf8_char(const utf8_t *s,int *pch);

uintptr_t string_get_length(const wchar_t *text)
{
	const wchar_t *p;
	
	p = text;
	
	while(*p)
	{
		p++;
	}
	
	return (uintptr_t)(p - text);
}

wchar_t *string_alloc(const wchar_t *s)
{
	uintptr_t wlen;
	wchar_t *p;
	
	wlen = string_get_length(s);
	p = (wchar_t *)mem_alloc(safe_size_mul_sizeof_wchar(safe_size_add_one(wlen)));
	
	CopyMemory(p,s,(wlen + 1) * sizeof(wchar_t));
		
	return p;
}

wchar_t *string_alloc_utf8(const utf8_t *s)
{
	uintptr_t wlen;
	wchar_t *p;
	
	wlen = MultiByteToWideChar(CP_UTF8,0,s,-1,0,0);
	
	p = (wchar_t *)mem_alloc(safe_size_mul_sizeof_wchar(safe_size_add_one(wlen)));
	
	// the conversion may fail (invalid utf-8, the ini path knows
	// them): terminate before the second attempt - the sibling
	// buffer's always-a-string rule, extended to the allocating
	// twin. an unallocated block scanned as text is worse than an
	// empty string.
	p[0] = 0;
	
	MultiByteToWideChar(CP_UTF8,0,s,-1,p,wlen+1);
		
	return p;
}

void string_copy(wchar_t *d,const wchar_t *s)
{
	uintptr_t size;
	
	size = STRING_SIZE - 1;
	
	while(*s)
	{
		if (!size) 
		{
			break;
		}
		
		size--;
		*d++ = *s++;
	}
	
	*d = 0;
}

void string_copy_with_bufsize(wchar_t *d,SIZE_T bufsize,const wchar_t *s)
{
	uintptr_t size;
	
	// bufsize 0 would wrap to SIZE_MAX below.
	if (!bufsize)
	{
		return;
	}
	
	size = bufsize - 1;
	
	while(*s)
	{
		if (!size) 
		{
			break;
		}
		
		size--;
		*d++ = *s++;
	}
	
	*d = 0;
}

void string_copy_utf8_string(wchar_t *buf,const utf8_t *s)
{
	// MultiByteToWideChar leaves the output unterminated when the
	// conversion fails: make sure the buffer is always a string.
	if (!MultiByteToWideChar(CP_UTF8,0,s,-1,buf,STRING_SIZE))
	{
		buf[0] = 0;
	}
}

void string_cat(wchar_t *buf,const wchar_t *s)
{
	wchar_t *d;
	uintptr_t size;
	
	size = STRING_SIZE;
	
	size--;
	
	d = buf;
	while((size) && (*d))
	{
		d++;
		size--;
	}
	
	while(*s)
	{
		if (!size) break;
		
		size--;
		*d++ = *s;
		s++;
	}
	
	*d = 0;
}

void string_cat_utf8(wchar_t *buf,const utf8_t *s)
{
	wchar_t s_wbuf[STRING_SIZE];
	
	string_copy_utf8_string(s_wbuf,s);
	
	string_cat(buf,s_wbuf);
}

void string_cat_path_separator(wchar_t *buf)
{
	uintptr_t len;
	
	len = string_get_length(buf);
	
	if ((len) && (buf[len-1] == '\\'))
	{
		return;
	}
	
	string_cat(buf,L"\\");
}

int string_compare(const wchar_t *s1,const wchar_t *s2)
{
	const wchar_t *p1;
	const wchar_t *p2;
	int c;
	
	p1 = s1;
	p2 = s2;
	
	for(;;)
	{
		c = *p1 - *p2;
		if (c) return c;
		
		if (!*p1) break;
		if (!*p2) break;
		
		p1++;
		p2++;
	}
	
	return 0;
}

int string_istartwith_lowercase_ascii(const wchar_t *s1,const char *lowercase_ascii_s2)
{
	const wchar_t *p1;
	const char *p2;
	
	p1 = s1;
	p2 = lowercase_ascii_s2;
	
	while(*p2)
	{
		if (wchar_lowercase_ascii(*p2) != *p1)
		{
			return 0;
		}
		
		p1++;
		p2++;
	}
	
	return 1;
}

int string_icompare_lowercase_ascii(const wchar_t *s1,const char *lowercase_ascii_s2)
{
	const wchar_t *p1;
	const char *p2;
	int c;
	
	p1 = s1;
	p2 = lowercase_ascii_s2;
	
	for(;;)
	{
		c = wchar_lowercase_ascii(*p1) - *p2;
		if (c) return c;
		
		if (!*p1) break;
		if (!*p2) break;
		
		p1++;
		p2++;
	}
	
	return 0;
}


int string_compare_ascii(const wchar_t *s1,const char *ascii_s2)
{
	const wchar_t *p1;
	const char *p2;
	int c;
	
	p1 = s1;
	p2 = ascii_s2;
	
	for(;;)
	{
		c = *p1 - *p2;
		if (c) return c;
		
		if (!*p1) break;
		if (!*p2) break;
		
		p1++;
		p2++;
	}
	
	return 0;
}

int string_to_int(wchar_t *s)
{
	int i;
	int sign;
	
	sign = 1;
	i = 0;
	
	if (*s == '-')
	{
		sign = -1;
		s++;
	}
	
	// saturated like utf8_to_int: an overflowing product is undefined
	// behaviour, and INT_MIN times -1 below would fault on x86.
	while(*s)
	{
		if ((*s >= '0') && (*s <= '9'))
		{
			int digit;

			digit = *s - '0';

			if (i <= (2147483647 - digit) / 10)
			{
				i = (i * 10) + digit;
			}
			else
			{
				i = 2147483647;
			}
		}
		
		s++;
	}
	
	return i * sign;
}

// %s = utf8, %S = wchar, %f == 0.3f
// the _n variants carry the destination capacity as an argument: the
// plain family budgets STRING_SIZE, so a shorter buffer handed to it
// would be written past its end (the skip tally's 64 wchar note was
// the one live case). a wbuf_size of 0 or less parks e behind d and
// only the terminator write survives - short of a null pointer, no
// argument can push the writer out of bounds.
void string_vprintf_n(wchar_t *wbuf,int wbuf_size,const char *format,va_list argptr)
{
	const char *fp;
	wchar_t *d;
	wchar_t *e;
	
	fp = format;
	d = wbuf;
	e = wbuf + wbuf_size - 1;
	
	while(*fp)
	{
		if (*fp == '%')
		{
			int leading_zero;
			
			fp++;
			
			leading_zero = 0;
			
			if (*fp == '0')
			{
				leading_zero = 1;
				fp++;
			}
			
			if (*fp == '.')
			{
				fp++;
				if ((*fp >= '0') && (*fp <= '9'))
				{
					fp++;
				}
			}
			
			switch(*fp)
			{
				case '%':
					if (d < e)
					{
						*d++ = '%';
					}
					break;

				case 'd':
				case 'u':
					{
						int num;
						wchar_t numbuf[64];
						const wchar_t *s;

						num = va_arg(argptr,int);

						string_format_number(numbuf,num);
						
						s = numbuf;
						
						while(*s)
						{
							if (d < e)
							{
								*d++ = *s;
							}
							
							s++;
						}
					}
					break;
			
				case 'c':
					{
						int ch;

						// ASCII ch
						ch = va_arg(argptr,int);

						if (d < e)
						{
							*d++ = ch;
						}
					}
					break;
								
				case 'C':
					{
						int ch;

						// wchar
						ch = va_arg(argptr,int);

						if (d < e)
						{
							*d++ = ch;
						}
					}
					break;
								
				case 'p':
					{
						uintptr_t num;
						wchar_t numbuf[64];
						const wchar_t *s;

						num = va_arg(argptr,uintptr_t);

						string_format_number(numbuf,num);
						
						s = numbuf;
						
						while(*s)
						{
							if (d < e)
							{
								*d++ = *s;
							}
							
							s++;
						}
					}
					break;

				case 'f':
					{
						int num;
						wchar_t numbuf[64];
						const wchar_t *s;
						uintptr_t lz;

						num = (int)(va_arg(argptr,double) * 1000.0f);
						
						if (num < 0)
						{
							if (d < e)
							{
								*d++ = '-';
							}
							
							num = -num;
						}

						string_format_number(numbuf,num / 1000);
						
						s = numbuf;
						
						while(*s)
						{
							if (d < e)
							{
								*d++ = *s;
							}
							
							s++;
						}

						if (d < e)
						{
							*d++ = '.';
						}

						string_format_number(numbuf,num % 1000);
						
						if (string_get_length(numbuf) <= 3)
						{
							for(lz=0;lz<3-string_get_length(numbuf);lz++)
							{
								if (d < e)
								{
									*d++ = '0';
								}
							}
						}

						s = numbuf;
						
						while(*s)
						{
							if (d < e)
							{
								*d++ = *s;
							}
							
							s++;
						}
					}
					break;

				case 's':
					{
						const utf8_t *utf8_string;
						wchar_t converted_s[STRING_SIZE];
						wchar_t *s;
						
						utf8_string = va_arg(argptr,const utf8_t *);
						
						string_copy_utf8_string(converted_s,utf8_string);
						s = converted_s;
						
						while(*s)
						{
							if (d < e)
							{
								*d++ = *s;
							}
							
							s++;
						}
					}
					break;

				case 'S':
					{
						const wchar_t *s;
						
						s = va_arg(argptr,const wchar_t *);
						
						while(*s)
						{
							if (d < e)
							{
								*d++ = *s;
							}
							
							s++;
						}
					}
					break;
			}

			fp++;
		}
		else
		{
			int ch;
			
			fp = _string_get_utf8_char(fp,&ch);
			
			if (d < e)
			{
				*d++ = ch;
			}
		}
	}
	
	*d = 0;
}

void string_vprintf(wchar_t *wbuf,const char *format,va_list argptr)
{
	string_vprintf_n(wbuf,STRING_SIZE,format,argptr);
}

// read a single character from a utf8 stream.
// returns the next character in the utf8 stream.
// sets pch to the read character.
static const utf8_t *_string_get_utf8_char(const utf8_t *s,int *pch)
{
	const utf8_t *p;
	
	p = s;
	
	if (*p & 0x80)
	{
		if (((*p & 0xE0) == 0xC0) && (p[1]))
		{
			*pch = ((*p & 0x1f) << 6) | (p[1] & 0x3f);

			p += 2;
		}
		else
		if (((*p & 0xF0) == 0xE0) && (p[1]) && (p[2]))
		{
			*pch = ((*p & 0x0f) << 12) | ((p[1] & 0x3f) << 6) | (p[2] & 0x3f);

			p += 3;
		}
		else
		if (((p[0] & 0xF8) == 0xF0)&& (p[1]) && (p[2]) && (p[3]))
		{
			*pch = ((*p & 0x07) << 18) | ((p[1] & 0x3f) << 12) | ((p[2] & 0x3f) << 6) | (p[3] & 0x3f);

			p += 4;
		}
		else
		{
			*pch = 0xffff;

			p++;
		}
	}
	else
	{
		*pch = *p;
		
		p++;
	}
	
	return p;
}

void string_printf(wchar_t *wbuf,const char *format,...)
{
	va_list args;
	
	va_start(args,format);
	string_vprintf_n(wbuf,STRING_SIZE,format,args);
	va_end(args);
}

void string_printf_n(wchar_t *wbuf,int wbuf_size,const char *format,...)
{
	va_list args;

	va_start(args,format);
	string_vprintf_n(wbuf,wbuf_size,format,args);
	va_end(args);
}

wchar_t *string_format_number(wchar_t *buf,__int64 number)
{
	wchar_t backbuf[MAX_PATH];
	wchar_t *n;
	wchar_t *d;
	
	d = buf;
	
	if (number < 0)
	{
		number = -number;
		*d++ = '-';
	}

	if (!number)
	{
		*d++ = '0';
		*d = 0;
		return d;
	}
	
	n = backbuf;
	
	while(number)
	{
		*n++ = (number % 10) + '0';
		number /= 10;
	}

	while(n > backbuf)
	{
		n--;
		
		*d = *n;
		
		d++;
	}
	*d = 0;
	
	return d;
}

int string_get_appdata_path(wchar_t *buf)
{
	LPITEMIDLIST pidl;
	int ret;
	
	ret = 0;

	if (SUCCEEDED(SHGetSpecialFolderLocation(0,CSIDL_APPDATA,&pidl)))
	{
		if (SHGetPathFromIDList(pidl,buf))
		{
			ret = 1;
		}

		CoTaskMemFree(pidl);
	}
	
	return ret;
}

const wchar_t *string_get_filename_part(const wchar_t *s)
{
	const wchar_t *p;
	const wchar_t *last;
	
	p = s;
	last = s;
	
	while(*p)	
	{
		if (*p == '\\')
		{
			last = p + 1;
		}
		
		p++;
	}
	
	return last;
}

BOOL string_path_combine_utf8(wchar_t *wbuf,const wchar_t *path,const utf8_t *filename)
{
	wchar_t subpath[STRING_SIZE];
	
	string_copy_utf8_string(subpath,filename);
	
	return string_path_combine(wbuf,path,subpath);
}

// path may be null - the documented contract marks the parameter
// optional without saying what a null directory answers; no caller
// here passes one, so nothing rides on it.
// answers FALSE when the combination does not fit: PathCombineW signals
// the overflow only through its return value, and the void signature
// dropped it on the floor - the caller then went on to stat, open or
// copy a buffer the combine never finished filling. the destination is
// emptied on failure so no caller can read a half written name.
BOOL string_path_combine(wchar_t *wbuf,const wchar_t *path,const wchar_t *filename)
{
	if (!PathCombine(wbuf,path,filename))
	{
		wbuf[0] = 0;
		
		return FALSE;
	}
	
	// the belt: a successful combine that still answered a name longer
	// than MAX_PATH would defeat every MAX_PATH gate downstream.
	if (!string_path_is_short(wbuf))
	{
		wbuf[0] = 0;
		
		return FALSE;
	}
	
	return TRUE;
}

// the long path boundary: windows spells a plain path limit as
// MAX_PATH characters *including* the terminator, so a name of
// MAX_PATH - 1 characters is the last one that needs no help.
int string_path_is_short(const wchar_t *path)
{
	SIZE_T len;

	len = (SIZE_T)string_get_length(path);
	
	return (safe_size_add(len,(SIZE_T)1)) <= (SIZE_T)MAX_PATH;
}

// can this name carry the "\\?\" prefix at all? the prefix hands the
// string to the object manager verbatim, which is only correct for a
// fully qualified name: a drive root ("C:\...") or a unc share
// ("\\server\share\..."). a relative or drive-relative name has no
// root for the prefix to hang on.
static int _viv_string_path_is_absolute(const wchar_t *path)
{
	if (path[0] == L'\\')
	{
		// a unc share only - a bare "\dir" is drive relative and the
		// object manager would read it as the machine itself.
		return (path[1] == L'\\');
	}
	
	if (((path[0] >= L'A') && (path[0] <= L'Z')) || ((path[0] >= L'a') && (path[0] <= L'z')))
	{
		if (path[1] == L':')
		{
			return ((path[2] == L'\\') || (path[2] == L'/'));
		}
	}
	
	return 0;
}

// a "." or ".." component: the normalization that used to fold those
// away does not run under the prefix, so the object manager would look
// for a directory literally named "." instead.
static int _viv_string_path_has_dot_component(const wchar_t *path)
{
	const wchar_t *p;
	
	p = path;
	
	while(*p)
	{
		const wchar_t *component;
		SIZE_T len;
		
		component = p;
		
		while((*p) && (*p != L'\\') && (*p != L'/'))
		{
			p++;
		}
		
		len = (SIZE_T)(p - component);
		
		if ((len == 1) && (component[0] == L'.'))
		{
			return 1;
		}
		
		if ((len == 2) && (component[0] == L'.') && (component[1] == L'.'))
		{
			return 1;
		}
		
		if (!*p)
		{
			break;
		}
		
		p++;
	}
	
	return 0;
}

// "\\?\" - the device path prefix that lifts the MAX_PATH ceiling.
// it is added ONLY when the path would not fit unprefixed: a short path
// is copied exactly as it was, because the prefix also changes the
// rules the object manager applies (no forward slash translation, no
// dot component folding) and must not perturb the names that never
// needed it. the api family this gate feeds (CreateFileW, CopyFileW,
// GetFileAttributesExW, FindFirstFileW) all accept the prefixed form.
// a long name that cannot carry the prefix - a relative name, one with
// a "." or ".." component - is refused here, so the caller answers
// SKIPPED_TOO_LONG instead of handing the api a name that resolves to
// somewhere else.
int string_path_long(wchar_t *wbuf,SIZE_T bufsize,const wchar_t *path)
{
	SIZE_T len;
	SIZE_T need;
	SIZE_T i;
	int is_extended;
	int is_unc;
	
	len = (SIZE_T)string_get_length(path);
	is_extended = ((len >= 4) && (path[0] == L'\\') && (path[1] == L'\\') && (path[2] == L'?') && (path[3] == L'\\'));
	is_unc = ((!is_extended) && (len >= 2) && (path[0] == L'\\') && (path[1] == L'\\'));
	
	if ((string_path_is_short(path)) || (is_extended))
	{
		need = safe_size_add(len,(SIZE_T)1);
	}
	else
	if (is_unc)
	{
		// "\\?\UNC\" replaces the leading "\\": adds 6 characters plus terminator.
		need = safe_size_add(safe_size_add(len,(SIZE_T)6),(SIZE_T)1);
	}
	else
	{
		// the 4 character prefix plus the terminator.
		need = safe_size_add(safe_size_add(len,(SIZE_T)4),(SIZE_T)1);
	}
	
	if (need > bufsize)
	{
		return 0;
	}
	
	if ((string_path_is_short(path)) || (is_extended))
	{
		string_copy_with_bufsize(wbuf,bufsize,path);
	}
	else
	{
		if ((!_viv_string_path_is_absolute(path)) || (_viv_string_path_has_dot_component(path)))
		{
			debug_printf("long path needs a form the prefix cannot carry: %S\n",path);
			
			return 0;
		}
		
		if (is_unc)
		{
			wbuf[0] = L'\\';
			wbuf[1] = L'\\';
			wbuf[2] = L'?';
			wbuf[3] = L'\\';
			wbuf[4] = L'U';
			wbuf[5] = L'N';
			wbuf[6] = L'C';
			wbuf[7] = L'\\';
			
			for(i=2;i<len;i++)
			{
				wbuf[8 + (i - 2)] = (path[i] == L'/') ? L'\\' : path[i];
			}
			
			wbuf[6 + len] = 0;
		}
		else
		{
			wbuf[0] = L'\\';
			wbuf[1] = L'\\';
			wbuf[2] = L'?';
			wbuf[3] = L'\\';
			
			for(i=0;i<len;i++)
			{
				wbuf[4 + i] = (path[i] == L'/') ? L'\\' : path[i];
			}
			
			wbuf[4 + len] = 0;
		}
	}
	
	return 1;
}

void string_get_path_part(wchar_t *wbuf,const wchar_t *s)
{
	const wchar_t *p;
	const wchar_t *last;
	
	p = s;
	last = s;
	
	while(*p)	
	{
		if (*p == '\\')
		{
			last = p;
		}
		
		p++;
	}
	
	os_copy_memory(wbuf,s,(char *)last - (char *)s);
	wbuf[last - s] = 0;
}

void string_get_exe_path(wchar_t *wbuf)
{
	wchar_t exe_filename[STRING_SIZE];

	GetModuleFileNameW(0,exe_filename,STRING_SIZE);
	string_get_path_part(wbuf,exe_filename);
}

// buf must have size STRING_SIZE + 1
void string_copy_double_null(wchar_t *buf,wchar_t *s)
{
	wchar_t *d;
	wchar_t *p;
	
	d = buf;
	p = s;
	
	while(*p)
	{
		*d++ = *p++;
	}

	*d++ = 0;
	*d = 0;	
}

// assumes buf is a filename only (no path)
void string_remove_extension(wchar_t *buf)
{
	wchar_t *p;
	wchar_t *last;
	
	last = 0;
	
	p = buf;
	while(*p)
	{
		if (*p == '.')
		{
			last = p;
		}
		
		p++;
	}
	
	if (last)
	{
		*last = 0;
	}
}

// does not include the dot.
// returns an empty string if no extension.
wchar_t *string_get_extension(const wchar_t *s)
{
	const wchar_t *p;
	const wchar_t *last;
	
	last = L"";
	
	p = s;
	while(*p)
	{
		if (*p == '.')
		{
			last = p + 1;
		}
		
		p++;
	}

	return (wchar_t *)last;	
}

wchar_t *string_skip_ws(const wchar_t *p)
{
	while(*p)
	{
		if (!wchar_is_ws(*p))
		{
			break;
		}
		
		p++;
	}
	
	return (wchar_t *)p;
}

wchar_t *string_get_word(wchar_t *p,wchar_t *buf,int buf_size)
{
	wchar_t *d;
	int is_quote;
	
	d = buf;
	is_quote = 0;

	while(*p)
	{
		if ((*p == '"') && (p[1] == '"'))
		{
			p += 2;
			
			// the word is longer than the destination: stop at the
			// capacity, the rest of the word is skipped below.
			if (d - buf < buf_size - 1)
			{
				*d++ = '"';
			}
		}
		else
		if (*p == '"')
		{
			is_quote = !is_quote;
			p++;
		}
		else
		if ((!is_quote) && (wchar_is_ws(*p)))
		{
			break;
		}
		else
		{
			// keep skipping the word, only copy what fits.
			if (d - buf < buf_size - 1)
			{
				*d++ = *p;
			}
			
			p++;
		}
	}
	
	*d = 0;
	
	return p;
}

int string_get_appdata_voidimageviewer_path(wchar_t *wbuf)
{
	wchar_t appdata_wbuf[STRING_SIZE];
	
	if (string_get_appdata_path(appdata_wbuf))
	{
		string_path_combine_utf8(wbuf,appdata_wbuf,(const utf8_t *)"voidImageViewer");

		return 1;
	}
	
	return 0;
}

BOOL string_is_dot(const wchar_t *s)
{
	const wchar_t *p;
	
	p = s;
	
	while(*p)
	{
		if (*p == '.')
		{
			return TRUE;
		}
		
		p++;
	}
	
	return FALSE;
}
