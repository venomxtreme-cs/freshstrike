/*
 * tier0 Android shim - reconstructed from the reference libtier0.so
 *
 * Prototypes below are taken verbatim from the reference library's DWARF:
 *   D:/MUSICAS/n/dep/NclNitroApi/dep/ncl-hl1-source-sdk/android_stubs/tier0/tier0_android.cpp
 *   e.g. `void Msg(const char*, ...)`, `void _SpewInfo(enum SpewType_t, const char*, int)`,
 *        `double Plat_FloatTime()`, `long ThreadInterlockedIncrement(volatile long*)`
 *
 * Unmangled (extern "C") entry points live here; the C++ overloads
 * (DevMsg/DevWarning/DevLog with just a format string) are in tier0_overloads.cpp
 * because an extern "C" and a C++ function cannot share one overload set.
 */

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#if defined(__ANDROID__)
#include <android/log.h>
#define NK_TAG "tier0"
#endif

enum SpewType_t
{
	SPEW_MESSAGE = 0,
	SPEW_WARNING,
	SPEW_ASSERT,
	SPEW_ERROR,
	SPEW_LOG,
	SPEW_TYPE_COUNT
};

enum SpewRetval_t
{
	SPEW_DEBUGGER = 0,
	SPEW_CONTINUE,
	SPEW_ABORT
};

typedef SpewRetval_t (*SpewOutputFunc_t)( SpewType_t, const char * );

/* layout not recoverable from DWARF; over-sized and zeroed so callers cannot
 * read past it. TODO: replace with the real struct from the SDK header. */
struct CPUInformation
{
	unsigned char opaque[512];
};

static SpewOutputFunc_t g_SpewOutputFunc = nullptr;
static int g_SpewActive = 1;

static SpewRetval_t DefaultSpew( SpewType_t type, const char *msg )
{
#if defined(__ANDROID__)
	__android_log_write( ANDROID_LOG_INFO, NK_TAG, msg );
#endif
	fputs( msg, stderr );
	fflush( stderr );

	if( type == SPEW_ERROR )
		return SPEW_CONTINUE; /* keep the UI alive; the real tier0 may abort */

	return SPEW_CONTINUE;
}

extern "C" {

void SpewOutputFunc( SpewOutputFunc_t func ) { g_SpewOutputFunc = func; }
SpewOutputFunc_t GetSpewOutputFunc( void ) { return g_SpewOutputFunc ? g_SpewOutputFunc : DefaultSpew; }
void SpewActivate( const char *group, int level ) { (void)group; (void)level; g_SpewActive = 1; }
bool IsSpewActive( const char *group, int level ) { (void)group; (void)level; return g_SpewActive != 0; }

void _SpewInfo( SpewType_t type, const char *file, int line )
{
	char hdr[512];
	snprintf( hdr, sizeof( hdr ), "%s(%d): spew type %d\n", file ? file : "?", line, (int)type );
	GetSpewOutputFunc( )( type, hdr );
}

SpewRetval_t _SpewMessage( const char *fmt, ... )
{
	char buf[4096];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	return GetSpewOutputFunc( )( SPEW_MESSAGE, buf );
}

SpewRetval_t _DSpewMessage( const char *file, int line, const char *fmt, ... )
{
	char buf[4096];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );

	char full[4352];
	snprintf( full, sizeof( full ), "%s(%d): %s", file ? file : "?", line, buf );
	return GetSpewOutputFunc( )( SPEW_MESSAGE, full );
}

#define NK_TIER0_LOG_FN( name, type )                       \
	void name( const char *fmt, ... )                       \
	{                                                       \
		char buf[4096];                                     \
		va_list ap;                                         \
		va_start( ap, fmt );                                \
		vsnprintf( buf, sizeof( buf ), fmt, ap );           \
		va_end( ap );                                       \
		GetSpewOutputFunc( )( type, buf );                  \
	}

NK_TIER0_LOG_FN( Msg, SPEW_MESSAGE )
NK_TIER0_LOG_FN( Warning, SPEW_WARNING )
NK_TIER0_LOG_FN( Error, SPEW_ERROR )
NK_TIER0_LOG_FN( ConMsg, SPEW_MESSAGE )
NK_TIER0_LOG_FN( ConWarning, SPEW_WARNING )
NK_TIER0_LOG_FN( ConLog, SPEW_LOG )
NK_TIER0_LOG_FN( Log, SPEW_LOG )
NK_TIER0_LOG_FN( NetMsg, SPEW_MESSAGE )
NK_TIER0_LOG_FN( NetWarning, SPEW_WARNING )
NK_TIER0_LOG_FN( NetLog, SPEW_LOG )
NK_TIER0_LOG_FN( DMsg, SPEW_MESSAGE )
NK_TIER0_LOG_FN( DWarning, SPEW_WARNING )
NK_TIER0_LOG_FN( DLog, SPEW_LOG )

/* the int-first variants are the unmangled symbols in the reference lib */
void DevMsg( int level, const char *fmt, ... )
{
	(void)level;
	char buf[4096];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	GetSpewOutputFunc( )( SPEW_MESSAGE, buf );
}

void DevWarning( int level, const char *fmt, ... )
{
	(void)level;
	char buf[4096];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	GetSpewOutputFunc( )( SPEW_WARNING, buf );
}

void DevLog( int level, const char *fmt, ... )
{
	(void)level;
	char buf[4096];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	GetSpewOutputFunc( )( SPEW_LOG, buf );
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wvarargs"

void AssertValidStringPtr( const char *ptr, int maxlen ) { (void)ptr; (void)maxlen; }
void _AssertValidReadPtr( void *ptr, int size ) { (void)ptr; (void)size; }
void _AssertValidWritePtr( void *ptr, int size ) { (void)ptr; (void)size; }
void _AssertValidReadWritePtr( void *ptr, int size ) { (void)ptr; (void)size; }
void _ExitOnFatalAssert( const char *file, int line )
{
	fprintf( stderr, "FATAL: %s(%d)\n", file ? file : "?", line );
	fflush( stderr );
	abort( );
}
bool ShouldUseNewAssertDialog( void ) { return false; }
bool DoNewAssertDialog( const char *file, int line, const char *expr )
{
	(void)file; (void)line; (void)expr;
	return false;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wreturn-type-c-linkage"
const CPUInformation &GetCPUInformation( void )
{
	static CPUInformation info;
	static bool init = false;
	if( !init )
	{
		memset( &info, 0, sizeof( info ));
		init = true;
	}
	return info;
}
#pragma clang diagnostic pop

bool Is64BitOS( void ) { return sizeof( void * ) == 8; }

double Plat_FloatTime( void )
{
	struct timespec ts;
	clock_gettime( CLOCK_MONOTONIC, &ts );
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

unsigned long Plat_MSTime( void )
{
	struct timespec ts;
	clock_gettime( CLOCK_MONOTONIC, &ts );
	return (unsigned long)( ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL );
}

char *GetCommandLine( void )
{
	static char empty[1] = { 0 };
	return empty;
}

long ThreadInterlockedIncrement( volatile long *p ) { return __atomic_add_fetch( p, 1, __ATOMIC_SEQ_CST ); }
long ThreadInterlockedDecrement( volatile long *p ) { return __atomic_sub_fetch( p, 1, __ATOMIC_SEQ_CST ); }
long ThreadInterlockedExchange( volatile long *p, long v ) { return __atomic_exchange_n( p, v, __ATOMIC_SEQ_CST ); }
long ThreadInterlockedExchangeAdd( volatile long *p, long v ) { return __atomic_fetch_add( p, v, __ATOMIC_SEQ_CST ); }
long ThreadInterlockedCompareExchange( volatile long *p, long set, long comp )
{
	long expected = comp;
	__atomic_compare_exchange_n( p, &expected, set, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST );
	return expected;
}
void *ThreadInterlockedExchangePointer( volatile void **p, void *v )
{
	void *volatile *slot = (void *volatile *)p;
	return __atomic_exchange_n( slot, v, __ATOMIC_SEQ_CST );
}
void *ThreadInterlockedCompareExchangePointer( volatile void **p, void *set, void *comp )
{
	void *volatile *slot = (void *volatile *)p;
	void *expected = comp;
	__atomic_compare_exchange_n( slot, &expected, set, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST );
	return expected;
}

} // extern "C"
