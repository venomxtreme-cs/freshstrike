/*
 * tier0 C++ overloads (mangled symbols in the reference libtier0.so):
 *   void DevMsg(const char*, ...)
 *   void DevWarning(const char*, ...)
 *   void DevLog(const char*, ...)
 *
 * They live in a separate TU because the same names also exist with C linkage
 * (int level first) in tier0_android.cpp, and C++ forbids mixing the two in one
 * overload set.
 */

#include <cstdarg>
#include <cstdio>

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
extern "C" SpewOutputFunc_t GetSpewOutputFunc( void );

static void NkEmit( SpewType_t type, const char *fmt, va_list ap )
{
	char buf[4096];
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	GetSpewOutputFunc( )( type, buf );
}

void DevMsg( const char *fmt, ... )
{
	va_list ap;
	va_start( ap, fmt );
	NkEmit( SPEW_MESSAGE, fmt, ap );
	va_end( ap );
}

void DevWarning( const char *fmt, ... )
{
	va_list ap;
	va_start( ap, fmt );
	NkEmit( SPEW_WARNING, fmt, ap );
	va_end( ap );
}

void DevLog( const char *fmt, ... )
{
	va_list ap;
	va_start( ap, fmt );
	NkEmit( SPEW_LOG, fmt, ap );
	va_end( ap );
}
