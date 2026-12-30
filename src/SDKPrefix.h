#pragma once
#include <windows.h>
#include <stdint.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cassert>
#include <limits>
#include <algorithm>
#include <atomic>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <functional>
using UInt8=unsigned char; using SInt8=signed char;
using UInt16=unsigned short; using SInt16=short;
using UInt32=unsigned long; using SInt32=long;
using UInt64=unsigned long long; using SInt64=long long;
using Float32=float;using Float64=double;
#define STATIC_ASSERT(x) static_assert(x,#x)
#define ASSERT(x) assert(x)
#define _MESSAGE(...) ((void)0)
#define _ERROR(...) ((void)0)
#define _WARNING(...) ((void)0)
#define WC_JOIN2(x,y) x##y
#define __MACRO_JOIN__(x,y) WC_JOIN2(x,y)
