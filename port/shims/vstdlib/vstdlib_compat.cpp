/*
 * vstdlib_compat.cpp - GoldSrc/NCL ABI adapters over original source-engine
 *
 * The NCL/NextClient game libraries were compiled against the old public
 * GoldSrc SDK headers:
 *
 *   public/tier0/icommandline.h      ICommandLine has 12 virtual methods and no
 *                                    HasParm/SetParm/ParmValueByIndex slots
 *   public/vstdlib/IKeyValuesSystem.h IKeyValuesSystem has 7 virtual methods and
 *                                    GetSymbolForString(const char *) with no
 *                                    bCreate argument
 *
 * The original source-engine vstdlib (nillerusr/source-engine) implements the
 * newer interfaces with extra virtual slots, and its KeyValuesSystem lives in
 * vstdlib/KeyValuesSystem.cpp (renamed to SE_KeyValuesSystem at compile time).
 * These thin adapters restore the old vtable layouts and forward every call to
 * the original implementations, so the rest of the engine is the real vstdlib.
 *
 * The random stream functions (RandomSeed/RandomFloat/RandomInt/... ) are not
 * adapted: source-engine's C signatures match the NCL SDK binary ABI.
 */

#include <stdint.h>

// ---------------------------------------------------------------------------
// source-engine modern interfaces (mirrored vtable order from the original
// public/vstdlib/IKeyValuesSystem.h and public/tier0/icommandline.h headers)
// ---------------------------------------------------------------------------

typedef intptr_t SeHKeySymbol;

class SeIKeyValuesSystem
{
public:
	virtual void RegisterSizeofKeyValues( int size ) = 0;
	virtual void *AllocKeyValuesMemory( int size ) = 0;
	virtual void FreeKeyValuesMemory( void *pMem ) = 0;
	virtual SeHKeySymbol GetSymbolForString( const char *name, bool bCreate = true ) = 0;
	virtual const char *GetStringForSymbol( SeHKeySymbol symbol ) = 0;
	virtual void AddKeyValuesToMemoryLeakList( void *pMem, SeHKeySymbol name ) = 0;
	virtual void RemoveKeyValuesFromMemoryLeakList( void *pMem ) = 0;
	virtual void AddFileKeyValuesToCache( const void *kv, const char *resourceName, const char *pathID ) = 0;
	virtual bool LoadFileKeyValuesFromCache( void *outKv, const char *resourceName, const char *pathID, void *filesystem ) const = 0;
	virtual void InvalidateCache() = 0;
	virtual void InvalidateCacheForFile( const char *resourceName, const char *pathID ) = 0;
};

class SeICommandLine
{
public:
	virtual void CreateCmdLine( const char *commandline ) = 0;
	virtual void CreateCmdLine( int argc, char **argv ) = 0;
	virtual const char *GetCmdLine( void ) const = 0;
	virtual const char *CheckParm( const char *psz, const char **ppszValue = 0 ) const = 0;
	virtual bool HasParm( const char *psz ) const = 0;
	virtual void RemoveParm( const char *parm ) = 0;
	virtual void AppendParm( const char *pszParm, const char *pszValues ) = 0;
	virtual const char *ParmValue( const char *psz, const char *pDefaultVal = 0 ) const = 0;
	virtual int ParmValue( const char *psz, int nDefaultVal ) const = 0;
	virtual float ParmValue( const char *psz, float flDefaultVal ) const = 0;
	virtual int ParmCount() const = 0;
	virtual int FindParm( const char *psz ) const = 0;
	virtual const char *GetParm( int nIndex ) const = 0;
	virtual void SetParm( int nIndex, const char *pNewParm ) = 0;
	virtual const char *ParmValueByIndex( int nIndex, const char *pDefaultVal = 0 ) const = 0;
};

extern "C" SeIKeyValuesSystem *SE_KeyValuesSystem();
extern "C" SeICommandLine *CommandLine_Tier0();
extern "C" const char *Plat_GetCommandLine();

// ---------------------------------------------------------------------------
// old NCL / GoldSrc interfaces
// ---------------------------------------------------------------------------

typedef int HKeySymbol;
#define INVALID_KEY_SYMBOL (-1)

class NclIKeyValuesSystem
{
public:
	virtual void RegisterSizeofKeyValues( int size ) = 0;
	virtual void *AllocKeyValuesMemory( int size ) = 0;
	virtual void FreeKeyValuesMemory( void *pMem ) = 0;
	virtual HKeySymbol GetSymbolForString( const char *name ) = 0;
	virtual const char *GetStringForSymbol( HKeySymbol symbol ) = 0;
	virtual void AddKeyValuesToMemoryLeakList( void *pMem, HKeySymbol name ) = 0;
	virtual void RemoveKeyValuesFromMemoryLeakList( void *pMem ) = 0;
};

class NclICommandLine
{
public:
	virtual void CreateCmdLine( const char *commandline ) = 0;
	virtual void CreateCmdLine( int argc, char **argv ) = 0;
	virtual const char *GetCmdLine( void ) const = 0;
	virtual const char *CheckParm( const char *psz, const char **ppszValue = 0 ) const = 0;
	virtual void RemoveParm( const char *parm ) = 0;
	virtual void AppendParm( const char *pszParm, const char *pszValues ) = 0;
	virtual const char *ParmValue( const char *psz, const char *pDefaultVal = 0 ) const = 0;
	virtual int ParmValue( const char *psz, int nDefaultVal ) const = 0;
	virtual float ParmValue( const char *psz, float flDefaultVal ) const = 0;
	virtual int ParmCount() const = 0;
	virtual int FindParm( const char *psz ) const = 0;
	virtual const char *GetParm( int nIndex ) const = 0;
};

// ---------------------------------------------------------------------------
// KeyValuesSystem adapter: old 7-slot vtable -> source-engine CKeyValuesSystem
// ---------------------------------------------------------------------------

class KeyValuesSystemAdapter : public NclIKeyValuesSystem
{
public:
	void RegisterSizeofKeyValues( int size ) override
	{
		SE_KeyValuesSystem()->RegisterSizeofKeyValues( size );
	}

	void *AllocKeyValuesMemory( int size ) override
	{
		return SE_KeyValuesSystem()->AllocKeyValuesMemory( size );
	}

	void FreeKeyValuesMemory( void *pMem ) override
	{
		SE_KeyValuesSystem()->FreeKeyValuesMemory( pMem );
	}

	HKeySymbol GetSymbolForString( const char *name ) override
	{
		// The old single-argument API always interns the string.
		return (HKeySymbol)SE_KeyValuesSystem()->GetSymbolForString( name, true );
	}

	const char *GetStringForSymbol( HKeySymbol symbol ) override
	{
		return SE_KeyValuesSystem()->GetStringForSymbol( (SeHKeySymbol)symbol );
	}

	void AddKeyValuesToMemoryLeakList( void *pMem, HKeySymbol name ) override
	{
		SE_KeyValuesSystem()->AddKeyValuesToMemoryLeakList( pMem, (SeHKeySymbol)name );
	}

	void RemoveKeyValuesFromMemoryLeakList( void *pMem ) override
	{
		SE_KeyValuesSystem()->RemoveKeyValuesFromMemoryLeakList( pMem );
	}
};

// ---------------------------------------------------------------------------
// CommandLine adapter: old 12-slot vtable -> source-engine CCommandLine
// ---------------------------------------------------------------------------

class CommandLineAdapter : public NclICommandLine
{
public:
	void CreateCmdLine( const char *commandline ) override
	{
		CommandLine_Tier0()->CreateCmdLine( commandline );
	}

	void CreateCmdLine( int argc, char **argv ) override
	{
		CommandLine_Tier0()->CreateCmdLine( argc, argv );
	}

	const char *GetCmdLine( void ) const override
	{
		return CommandLine_Tier0()->GetCmdLine();
	}

	const char *CheckParm( const char *psz, const char **ppszValue = 0 ) const override
	{
		return CommandLine_Tier0()->CheckParm( psz, ppszValue );
	}

	void RemoveParm( const char *parm ) override
	{
		CommandLine_Tier0()->RemoveParm( parm );
	}

	void AppendParm( const char *pszParm, const char *pszValues ) override
	{
		CommandLine_Tier0()->AppendParm( pszParm, pszValues );
	}

	const char *ParmValue( const char *psz, const char *pDefaultVal = 0 ) const override
	{
		return CommandLine_Tier0()->ParmValue( psz, pDefaultVal );
	}

	int ParmValue( const char *psz, int nDefaultVal ) const override
	{
		return CommandLine_Tier0()->ParmValue( psz, nDefaultVal );
	}

	float ParmValue( const char *psz, float flDefaultVal ) const override
	{
		return CommandLine_Tier0()->ParmValue( psz, flDefaultVal );
	}

	int ParmCount() const override
	{
		return CommandLine_Tier0()->ParmCount();
	}

	int FindParm( const char *psz ) const override
	{
		return CommandLine_Tier0()->FindParm( psz );
	}

	const char *GetParm( int nIndex ) const override
	{
		return CommandLine_Tier0()->GetParm( nIndex );
	}
};

static KeyValuesSystemAdapter g_KeyValuesSystemAdapter;
static CommandLineAdapter g_CommandLineAdapter;

#define VSTDLIB_COMPAT_EXPORT __attribute__( ( visibility( "default" ) ) )

extern "C" {

VSTDLIB_COMPAT_EXPORT NclIKeyValuesSystem *KeyValuesSystem()
{
	return &g_KeyValuesSystemAdapter;
}

VSTDLIB_COMPAT_EXPORT NclICommandLine *CommandLine()
{
	// source-engine's CCommandLine starts with m_pszCmdLine == NULL and only
	// fills it when CreateCmdLine() is called. The engine never calls the
	// source-engine singleton, but NCL vgui2 calls GetCmdLine()/FindParm()
	// unconditionally, so seed it from the process command line on first use.
	static bool s_bSeeded = false;
	if ( !s_bSeeded )
	{
		s_bSeeded = true;
		if ( !CommandLine_Tier0()->GetCmdLine() )
		{
			const char *pszCmdLine = Plat_GetCommandLine();
			CommandLine_Tier0()->CreateCmdLine( pszCmdLine ? pszCmdLine : "" );
		}
	}
	return &g_CommandLineAdapter;
}

} // extern "C"

// ---------------------------------------------------------------------------
// static runtime keep-alive
//
// The NCL libraries resolve __dynamic_cast, __emutls_get_address and the
// std::logic_error/runtime_error exception classes from libvstdlib.so (as they
// do in the reference APK), but nothing in vstdlib itself references them and
// the NDK link runs with --gc-sections. These exported references force the
// static libc++_static / libc++abi / compiler-rt archive members to be linked
// and kept alive; vstdlib.map exports their symbols.
// ---------------------------------------------------------------------------

extern "C" void __ncl_dynamic_cast_symbol() __asm__( "__dynamic_cast" );
extern "C" void __ncl_emutls_get_address_symbol() __asm__( "__emutls_get_address" );
// libc++_static.a: stdexcept.cpp.o (logic_error/runtime_error constructors)
extern "C" void __ncl_stdexcept_symbol() __asm__( "_ZNSt11logic_errorC2EPKc" );
// libc++abi.a: stdlib_stdexcept.cpp.o (their virtual methods, RTTI, derivations)
extern "C" void __ncl_abi_stdexcept_symbol() __asm__( "_ZNSt12length_errorD1Ev" );
// libc++_static.a: hash.cpp.o (std::__next_prime used by NCL hash tables)
#if defined( __LP64__ )
extern "C" void __ncl_hash_symbol() __asm__( "_ZNSt6__ndk112__next_primeEm" );
#else
extern "C" void __ncl_hash_symbol() __asm__( "_ZNSt6__ndk112__next_primeEj" );
#endif

extern "C" {

VSTDLIB_COMPAT_EXPORT const void *__vstdlib_runtime_symbols( int index )
{
	switch ( index )
	{
	case 0:
		return reinterpret_cast<const void *>( &__ncl_dynamic_cast_symbol );
	case 1:
		return reinterpret_cast<const void *>( &__ncl_emutls_get_address_symbol );
	case 2:
		return reinterpret_cast<const void *>( &__ncl_stdexcept_symbol );
	case 3:
		return reinterpret_cast<const void *>( &__ncl_abi_stdexcept_symbol );
	case 4:
		return reinterpret_cast<const void *>( &__ncl_hash_symbol );
	default:
		return nullptr;
	}
}

} // extern "C"
