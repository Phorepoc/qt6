// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_native.cpp -- what the C library of the system lacks or gets wrong and modern C++ needs, on the kernel's and the file server's own
// calls. Compiled on the native Symbian line; C linkage only. Linked into every image from libphcompat.a, where a name defined here goes
// before the C library's export of the same name.
#include <e32std.h>
#include <e32math.h>
#include <e32svr.h>
#include <f32file.h>
#include <hal.h>
#include <u32hal.h>

typedef __SIZE_TYPE__ size_t_;
struct ph_timespec { long tv_sec; long tv_nsec; };
extern "C" int* __errno(void);
enum { EErrInval = 22, EErrFault = 14, EErrNoEnt = 2, EErrIo = 5 };

#include "../include/phq_native.h"
extern "C" {

#ifndef PHQ_SYSTEM_CLOCK
// ---- clocks. Open C 1.7's clock_gettime leaves the microseconds since the year 0 in tv_nsec and knows no monotonic clock.
// Realtime: the kernel's UTC, in microseconds. Monotonic: the nanokernel tick (a millisecond), its
// 32 bits extended to 64 for this process: the count of wraps is kept in the upper half of one word that only grows.
static volatile TUint64 gTick;

static TUint64 Ticks()
	{
	for (;;)
		{
		TUint64 last = __atomic_load_n(&gTick, __ATOMIC_ACQUIRE);
		TUint32 now = User::NTickCount();
		TUint64 t = (last & ~(TUint64)0xffffffffu) | now;
		if (now < (TUint32)last)
			{
			if ((TUint32)last - now < 0x80000000u)
				return last;					// another thread stored a later tick meanwhile
			t += (TUint64)1 << 32;
			}
		if (t == last || __atomic_compare_exchange_n(&gTick, &last, t, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
			return t;
		}
	}

int clock_gettime(int aClock, ph_timespec* aTime)
	{
	if (!aTime)
		{
		*__errno() = EErrFault;
		return -1;
		}
	if (aClock == 0)							// CLOCK_REALTIME
		{
		TTime t;
		t.UniversalTime();
		TInt64 us = t.Int64() - MAKE_TINT64(0x00dcddb3, 0x0f2f8000);	// 1970-01-01
		aTime->tv_sec = us / 1000000;
		aTime->tv_nsec = (us % 1000000) * 1000;
		return 0;
		}
	if (aClock == 4 || aClock == 6 || aClock == 7)			// CLOCK_MONOTONIC (Open C's number), _COARSE, CLOCK_BOOTTIME
		{
		static TInt period;
		if (!period && HAL::Get(HAL::ENanoTickPeriod, period) != KErrNone)
			period = 1000;
		TUint64 us = Ticks() * period;
		aTime->tv_sec = us / 1000000;
		aTime->tv_nsec = (us % 1000000) * 1000;
		return 0;
		}
	*__errno() = EErrInval;
	return -1;
	}

int clock_getres(int aClock, ph_timespec* aTime)
	{
	if (aClock != 0 && aClock != 4 && aClock != 6 && aClock != 7)
		{
		*__errno() = EErrInval;
		return -1;
		}
	if (aTime)
		{
		aTime->tv_sec = 0;
		aTime->tv_nsec = 1000000;
		}
	return 0;
	}
#endif // PHQ_SYSTEM_CLOCK

// ---- randomness: the kernel's generator
unsigned ph_random32(void) { return Math::Random(); }
void ph_random_bytes(void* aBuf, unsigned aLen)
	{
	TPtr8 p((TUint8*)aBuf, aLen, aLen);
	Math::Random(p);
	}

// ---- the program's own path (Open C has no /proc and no getprogname with a path): UTF-16, the length or an error of the system
int phq_program_path(unsigned short* aBuf, int aMax)
	{
	TFileName n;
	n = RProcess().FileName();
	if (n.Length() > aMax)
		return KErrOverflow;
	Mem::Copy(aBuf, n.Ptr(), n.Length() * 2);
	return n.Length();
	}
unsigned long long phq_process_id(void) { return RProcess().Id().Id(); }
unsigned long long phq_thread_id(void) { return RThread().Id().Id(); }
int phq_cpu_count(void)
	{
	TInt n = UserSvr::HalFunction(EHalGroupKernel, EKernelHalNumLogicalCpus, 0, 0);
	return n > 0 ? n : 1;
	}
void phq_debug_print(const char* aText, int aLen)
	{
	// one kernel trace line for a line of text (256 bytes is its limit)
	while (aLen > 0)
		{
		TInt n = Min(aLen, 200);
		TPtrC8 p((const TUint8*)aText, n);
		RDebug::RawPrint(p);
		aText += n;
		aLen -= n;
		}
	RDebug::RawPrint(_L8("\n"));
	}
void phq_thread_name(const char* aName)
	{
	TBuf<80> b;
	TPtrC8 p((const TUint8*)aName);
	b.Copy(p.Left(Min(p.Length(), b.MaxLength())));
	for (TInt i = 0; i < b.Length(); ++i)
		if (b[i] == ':' || b[i] == '*' || b[i] == '?' || b[i] > 126 || b[i] < 32)
			b[i] = '_';							// not allowed in the name of a kernel object
	User::RenameThread(b);
	}

// ---- file systems: the volume of a path ("C:\\..." or "/c/..."; without a drive: C:)
int phq_volume_info(int aDrive, phq_volume* aOut)
	{
	RFs fs;
	TInt r = fs.Connect();
	if (r != KErrNone)
		return r;
	TVolumeInfo v;
	r = fs.Volume(v, aDrive);
	if (r == KErrNone)
		{
		aOut->iSize = v.iSize; aOut->iFree = v.iFree; aOut->iUniqueId = v.iUniqueID; aOut->iDrive = aDrive;
		aOut->iType = v.iDrive.iType;
		aOut->iReadOnly = (v.iDrive.iMediaAtt & KMediaAttWriteProtected) || v.iDrive.iType == EMediaRom;
		TPtr8 n((TUint8*)aOut->iName, sizeof(aOut->iName));
		n.Copy(v.iName.Left(sizeof(aOut->iName) - 1)); n.ZeroTerminate();
		TFileName fsn;
		TPtr8 f((TUint8*)aOut->iFileSystem, sizeof(aOut->iFileSystem));
		if (fs.FileSystemName(fsn, aDrive) == KErrNone)
			f.Copy(fsn.Left(sizeof(aOut->iFileSystem) - 1));
		f.ZeroTerminate();
		}
	fs.Close();
	return r;
	}

unsigned phq_drives(void)
	{
	RFs fs;
	if (fs.Connect() != KErrNone)
		return 0;
	TDriveList l;
	TUint m = 0;
	if (fs.DriveList(l) == KErrNone)
		for (TInt i = 0; i < 26; ++i)
			if (l[i])
				m |= 1u << i;
	fs.Close();
	return m;
	}

// ---- the language of the device as a locale name ("en_GB"), "C" for one the table does not have
static const struct { TUint8 iLang; char iName[7]; } KLocales[] = {
	{0,"C"}, {1,"en_GB"}, {2,"fr_FR"}, {3,"de_DE"}, {4,"es_ES"}, {5,"it_IT"}, {6,"sv_SE"}, {7,"da_DK"}, {8,"nb_NO"}, {9,"fi_FI"},
	{10,"en_US"}, {11,"fr_CH"}, {12,"de_CH"}, {13,"pt_PT"}, {14,"tr_TR"}, {15,"is_IS"}, {16,"ru_RU"}, {17,"hu_HU"}, {18,"nl_NL"},
	{19,"nl_BE"}, {20,"en_AU"}, {21,"fr_BE"}, {22,"de_AT"}, {23,"en_NZ"}, {24,"fr_FR"}, {25,"cs_CZ"}, {26,"sk_SK"}, {27,"pl_PL"},
	{28,"sl_SI"}, {29,"zh_TW"}, {30,"zh_HK"}, {31,"zh_CN"}, {32,"ja_JP"}, {33,"th_TH"}, {34,"af_ZA"}, {35,"sq_AL"}, {36,"am_ET"},
	{37,"ar_EG"}, {38,"hy_AM"}, {39,"fil_PH"}, {40,"be_BY"}, {41,"bn_BD"}, {42,"bg_BG"}, {43,"my_MM"}, {44,"ca_ES"}, {45,"hr_HR"},
	{46,"en_CA"}, {47,"en_GB"}, {48,"en_ZA"}, {49,"et_EE"}, {50,"fa_IR"}, {51,"fr_CA"}, {52,"gd_GB"}, {53,"ka_GE"}, {54,"el_GR"},
	{55,"el_CY"}, {56,"gu_IN"}, {57,"he_IL"}, {58,"hi_IN"}, {59,"id_ID"}, {60,"ga_IE"}, {61,"it_CH"}, {62,"kn_IN"}, {63,"kk_KZ"},
	{64,"km_KH"}, {65,"ko_KR"}, {66,"lo_LA"}, {67,"lv_LV"}, {68,"lt_LT"}, {69,"mk_MK"}, {70,"ms_MY"}, {71,"ml_IN"}, {72,"mr_IN"},
	{73,"ro_MD"}, {74,"mn_MN"}, {75,"nn_NO"}, {76,"pt_BR"}, {77,"pa_IN"}, {78,"ro_RO"}, {79,"sr_RS"}, {80,"si_LK"}, {81,"so_SO"},
	{82,"es_ES"}, {83,"es_419"}, {84,"sw_TZ"}, {85,"sv_FI"}, {87,"ta_IN"}, {88,"te_IN"}, {89,"bo_CN"}, {90,"ti_ER"}, {91,"tr_CY"},
	{92,"tk_TM"}, {93,"uk_UA"}, {94,"ur_PK"}, {96,"vi_VN"}, {97,"cy_GB"}, {98,"zu_ZA"}, {101,"st_ZA"}, {102,"eu_ES"}, {103,"gl_ES"},
	{104,"jv_ID"}, {108,"or_IN"}, {113,"ps_AF"}, {114,"ha_NG"}, {115,"om_ET"}, {120,"yo_NG"}, {122,"ig_NG"}, {123,"mg_MG"},
	{124,"ne_NP"}, {125,"as_IN"}, {126,"sn_ZW"}, {178,"ug_CN"}, {180,"rw_RW"}, {181,"xh_ZA"}, {187,"ki_KE"}, {190,"rn_BI"},
	{193,"tn_ZA"}, {201,"wo_SN"}, {203,"ts_ZA"}, {205,"ky_KG"}, {206,"lg_UG"}, {212,"ln_CD"}, {216,"tt_RU"},
	};
const char* phq_locale_name(void)
	{
	TInt l = User::Language() & 0x3ff;						// (the dialect bits above: a customisation)
	for (TUint i = 0; i < sizeof(KLocales) / sizeof(KLocales[0]); ++i)
		if (KLocales[i].iLang == l)
			return KLocales[i].iName;
	return "C";
	}
void phq_kernel_version(int* aMajor, int* aMinor, int* aBuild)
	{
	TVersion v = User::Version();
	*aMajor = v.iMajor; *aMinor = v.iMinor; *aBuild = v.iBuild;
	}

// ---- processes
unsigned phq_secure_id(void) { return RProcess().SecureId().iId; }
int phq_process_running(unsigned long long aPid)
	{
	RProcess p;
	if (p.Open(TProcessId(aPid)) != KErrNone)
		return 0;
	TBool run = p.ExitType() == EExitPending;
	p.Close();
	return run;
	}
int phq_process_name(unsigned long long aPid, unsigned short* aBuf, int aMax)
	{
	RProcess p;
	TInt r = p.Open(TProcessId(aPid));
	if (r != KErrNone)
		return r;
	TFileName n;
	n = p.FileName();
	p.Close();
	if (n.Length() > aMax)
		return KErrOverflow;
	Mem::Copy(aBuf, n.Ptr(), n.Length() * 2);
	return n.Length();
	}

// ---- libraries
int phq_library_load(const unsigned short* aName, int aLength, void** aHandle)
	{
	RLibrary own;
	TInt r = own.Load(TPtrC16(aName, aLength));
	if (r != KErrNone)
		return r;
	RLibrary all = own;										// the handle of a load belongs to the thread
	r = all.Duplicate(RThread(), EOwnerProcess);
	own.Close();
	if (r == KErrNone)
		*aHandle = (void*)(TUint64)(TUint32)all.Handle();
	return r;
	}
void* phq_library_lookup(void* aHandle, int aOrdinal)
	{
	RLibrary l;
	l.SetHandle((TInt)(TInt64)aHandle);
	return (void*)l.Lookup(aOrdinal);
	}

} // extern "C"
