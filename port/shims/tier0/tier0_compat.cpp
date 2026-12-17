/*
 * tier0_compat.cpp - GoldSrc/NCL ABI adapters over original source-engine tier0
 *
 * The original tier0 implementation exports the modern Source API. A handful
 * of unmangled entry points that GoldSrc (and the NextClient vgui2 build)
 * imports are either renamed upstream or only exist as 32-bit inline helpers:
 *
 *   GetCommandLine()                 plain C alias of Plat_GetCommandLine()
 *   ThreadInterlockedIncrement(long*)        old long-sized atomic helpers
 *   ThreadInterlockedDecrement(long*)
 *   ThreadInterlockedExchange(long*, long)
 *   ThreadInterlockedExchangeAdd(long*, long)
 *   ThreadInterlockedCompareExchange(long*, long, long)
 *
 * Everything else (Msg, Warning, Error, spew, assert dialogs, Plat_FloatTime,
 * Plat_MSTime, GetCPUInformation, ...) comes straight from source-engine.
 */

#include <stdint.h>

extern "C" {

const char *Plat_GetCommandLine( void );

char *GetCommandLine( void )
{
	return const_cast<char *>( Plat_GetCommandLine( ) );
}

long ThreadInterlockedIncrement( volatile long *p )
{
	return __atomic_add_fetch( p, 1, __ATOMIC_SEQ_CST );
}

long ThreadInterlockedDecrement( volatile long *p )
{
	return __atomic_sub_fetch( p, 1, __ATOMIC_SEQ_CST );
}

long ThreadInterlockedExchange( volatile long *p, long value )
{
	return __atomic_exchange_n( p, value, __ATOMIC_SEQ_CST );
}

long ThreadInterlockedExchangeAdd( volatile long *p, long value )
{
	return __atomic_fetch_add( p, value, __ATOMIC_SEQ_CST );
}

long ThreadInterlockedCompareExchange( volatile long *p, long value, long comperand )
{
	long expected = comperand;
	__atomic_compare_exchange_n( p, &expected, value, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST );
	return expected;
}

#if !defined( __LP64__ )
/*
 * On 32-bit ABIs source-engine only has C++ inline helpers for the pointer
 * interlocked ops, while the old GoldSrc/NCL headers import them as C symbols
 * (on LP64 source-engine already defines and exports the extern "C" forms).
 */
void *ThreadInterlockedExchangePointer( void *volatile *p, void *value )
{
	return __atomic_exchange_n( p, value, __ATOMIC_SEQ_CST );
}

void *ThreadInterlockedCompareExchangePointer( void *volatile *p, void *value, void *comperand )
{
	void *expected = comperand;
	__atomic_compare_exchange_n( p, &expected, value, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST );
	return expected;
}
#endif

} // extern "C"
