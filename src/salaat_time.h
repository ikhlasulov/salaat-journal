/*
 * salaat_time.h — public ABI for the Salaat Time engine DLL.
 *
 * The DLL exports the same entry points as the original SalaatTime.dll:
 * getPrayer, getNorthQibla, and the four COM stubs. The structures below
 * describe the memory layout used by the VB6 application.
 *
 * License: GPL-3.0-or-later (this wrapper); ITL parts are LGPL-2.1.
 */

#ifndef SALAAT_TIME_H
#define SALAAT_TIME_H

#if defined(_WIN32) || defined(__CYGWIN__)
#  include <windows.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Calling convention: VB6 Declare uses __stdcall on x86. */
#if defined(_WIN32) || defined(__CYGWIN__)
#  if defined(SALAAT_BUILD_DLL)
#    define SALAAT_API __declspec(dllexport)
#  else
#    define SALAAT_API __declspec(dllimport)
#  endif
#  define SALAAT_CALL __stdcall
#else
#  define SALAAT_API
#  define SALAAT_CALL
#endif

/* Prayer index values (1-based). */
#define SALAAT_PRAYER_FAJR      1
#define SALAAT_PRAYER_SHUROOQ   2
#define SALAAT_PRAYER_DHUHR     3
#define SALAAT_PRAYER_ASR       4
#define SALAAT_PRAYER_MAGHRIB   5
#define SALAAT_PRAYER_ISHAA     6

/* Method index values used by the application.
 * 1..6 are built-in methods; 0 and anything outside 1..6 are custom. */
#define SALAAT_METHOD_CUSTOM          0
#define SALAAT_METHOD_EGYPT           1  /* 19.5 / 17.5 */
#define SALAAT_METHOD_KARACHI         2  /* 18 / 18 */
#define SALAAT_METHOD_KARACHI_HANAFI  3  /* 18 / 18, mathhab=2 */
#define SALAAT_METHOD_ISNA            4  /* 15 / 15 */
#define SALAAT_METHOD_MWL             5  /* 18 / 17 */
#define SALAAT_METHOD_UMM_AL_QURA     6  /* 18.5 / 90 min */

/* Extreme-latitude methods (match ITL). */
#define SALAAT_EXTREME_NONE                          0
#define SALAAT_EXTREME_NEAR_LAT_ALL                  1
#define SALAAT_EXTREME_NEAR_LAT_FAJR_ISHA            2
#define SALAAT_EXTREME_NEAR_LAT_FAJR_ISHA_IF_INVALID 3
#define SALAAT_EXTREME_NEAR_GOOD_DAY_ALL             4
#define SALAAT_EXTREME_NEAR_GOOD_DAY_FAJR_ISHA_IF_INV 5  /* default */
#define SALAAT_EXTREME_1_7_NIGHT_ALL                 6
#define SALAAT_EXTREME_1_7_NIGHT_FAJR_ISHA_IF_INV    7
#define SALAAT_EXTREME_1_7_DAY_ALL                   8
#define SALAAT_EXTREME_1_7_DAY_FAJR_ISHA_IF_INV      9
#define SALAAT_EXTREME_HALF_NIGHT_ALL                10
#define SALAAT_EXTREME_HALF_NIGHT_FAJR_ISHA_IF_INV   11
#define SALAAT_EXTREME_MIN_FROM_SHUROOQ_MAGHRIB_ALL  12
#define SALAAT_EXTREME_MIN_FROM_SHUROOQ_MAGHRIB_INV  13
#define SALAAT_EXTREME_NEAR_GOOD_DAY_IF_EITHER_INV   14
#define SALAAT_EXTREME_ANGLE_BASED_IF_INVALID        15

/* Rounding methods (match ITL). */
#define SALAAT_ROUND_NONE       0
#define SALAAT_ROUND_NORMAL     1
#define SALAAT_ROUND_SPECIAL    2  /* default, round down Shurooq/Imsaak */
#define SALAAT_ROUND_AGGRESSIVE 3

/* Mathhab (Asr shadow ratio). */
#define SALAAT_MATHHAB_SHAFI    1
#define SALAAT_MATHHAB_HANAFI   2

/* Location structure — matches ITL Location (7 fields, 0x38 bytes).
 * The application sends pressure=1010 and temperature=10 by default. */
#pragma pack(push, 8)
typedef struct {
    double degreeLong;   /* +0x00  East longitude > 0 */
    double degreeLat;    /* +0x08  North latitude > 0 */
    double gmtDiff;      /* +0x10  Hours, fractional (e.g., 5.5) */
    int    dst;          /* +0x18  0/1 */
    double seaLevel;     /* +0x20  Meters */
    double pressure;     /* +0x28  mbar */
    double temperature;  /* +0x30  Celsius */
} SalaatLocation;        /* 0x38 bytes */
#pragma pack(pop)

/* Method structure — VB6 UDT layout (4-byte packing, 0x74 bytes).
 * The DLL converts this structure field by field into ITL's Method;
 * it never passes the packed structure directly to ITL. */
#pragma pack(push, 4)
typedef struct {
    double fajrAng;       /* +0x00  Fajr angle */
    double ishaaAng;      /* +0x08  Ishaa angle */
    double imsaakAng;     /* +0x10  Imsaak angle difference (default 1.5) */
    int    fajrInv;       /* +0x18  Fajr interval (minutes) */
    int    ishaaInv;      /* +0x1c  Ishaa interval (minutes, 0 = angle) */
    int    imsaakInv;     /* +0x20  Imsaak interval */
    int    round;         /* +0x24  Rounding method */
    int    mathhab;       /* +0x28  Mathhab (1=Shafi, 2=Hanafi) */
    double nearestLat;    /* +0x2c  Nearest latitude for extreme methods */
    int    extreme;       /* +0x34  Extreme method (0..15) */
    double extremeLat;    /* +0x38  Latitude threshold for extreme methods */
    int    offset;        /* +0x40  Enable offsets */
    double offList[6];    /* +0x44  Per-prayer offsets in minutes */
} SalaatMethod;           /* 0x74 bytes */
#pragma pack(pop)

/* Date structure (3 ints, 0x0c bytes). */
typedef struct {
    int day;      /* +0x00 */
    int month;    /* +0x04 */
    int year;     /* +0x08 */
} SalaatDate;

/* Output structure (4 ints, 0x10 bytes). */
typedef struct {
    int hour;       /* +0x00 */
    int minute;     /* +0x04 */
    int second;     /* +0x08 */
    int isExtreme;  /* +0x0c  1 if calculated by an extreme-latitude method */
} SalaatPrayerOut;

/* ============================================================
 * Exported functions
 * ============================================================ */

/* Get one prayer time.
 *
 * Parameters:
 *   out           - [out] hour, minute, second, isExtreme
 *   location      - [in]  SalaatLocation
 *   method        - [in/out] SalaatMethod; normalized in place
 *   date          - [in]  SalaatDate (day, month, year)
 *   prayerIndex   - [in]  1..6 (Fajr, Shurooq, Dhuhr, Asr, Maghrib, Ishaa)
 *   methodIndex   - [in]  0=custom, 1..6=built-in method
 *
 * Calling convention: __stdcall (callee cleans stack, 6 args = 24 bytes).
 * Stack cleanup: ret 0x18.
 */
SALAAT_API void SALAAT_CALL getPrayer(
    SalaatPrayerOut *out,
    const SalaatLocation *location,
    SalaatMethod *method,
    const SalaatDate *date,
    int prayerIndex,
    int methodIndex
);

/* Get the Qibla direction.
 *
 * Returns a signed angle in degrees. The unmodified application expects the
 * original DLL convention: negative values are shown as abs(q) clockwise from
 * North, positive values as (360 - q) clockwise from North. The DLL preserves
 * that convention; normalizing to 0..360 would break the existing UI.
 *
 * Calling convention: __stdcall, 1 arg = 4 bytes, ret 0x04.
 */
SALAAT_API double SALAAT_CALL getNorthQibla(const SalaatLocation *location);

/* COM exports kept for binary compatibility. The DLL is app-local and does
 * not need registration. */
#if defined(_WIN32) || defined(__CYGWIN__)
SALAAT_API HRESULT SALAAT_CALL DllCanUnloadNow(void);
SALAAT_API HRESULT SALAAT_CALL DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv);
SALAAT_API HRESULT SALAAT_CALL DllRegisterServer(void);
SALAAT_API HRESULT SALAAT_CALL DllUnregisterServer(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* SALAAT_TIME_H */
