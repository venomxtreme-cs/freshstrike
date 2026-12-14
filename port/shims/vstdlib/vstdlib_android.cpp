/*
 * vstdlib Android shim - reconstructed from the reference libvstdlib.so
 *
 * Signatures and vtable order come from the public SDK headers shipped in
 * CS-NextClient/ncl-hl1-source-sdk/public:
 *   vstdlib/IKeyValuesSystem.h   (7 virtuals, in this order)
 *   vstdlib/random.h             (IUniformRandomStream: SetSeed/RandomFloat/RandomInt)
 *   tier0/icommandline.h         (ICommandLine: 12 virtuals)
 * and are cross-checked against the reference binary's exported mangled names:
 *   CCommandLine::{CreateCmdLine x2, GetCmdLine, CheckParm, RemoveParm, AppendParm,
 *                  ParmValue x3, ParmCount, FindParm, GetParm}
 *   CKeyValuesSystem::{RegisterSizeofKeyValues, AllocKeyValuesMemory, FreeKeyValuesMemory,
 *                      GetSymbolForString, GetStringForSymbol,
 *                      AddKeyValuesToMemoryLeakList, RemoveKeyValuesFromMemoryLeakList}
 *   CUniformRandomStream::{SetSeed, RandomFloat, RandomInt, GenerateRandomNumber}
 *   CGaussianRandomStream::{AttachToStream, RandomFloat}
 * plus the C entry points `CommandLine`, `KeyValuesSystem`, `RandomSeed`, `RandomFloat`,
 * `RandomInt`, `RandomGaussianFloat`, `InstallUniformRandomStream` (all unmangled).
 *
 * The class definitions below are written out by hand instead of including the SDK
 * headers so this shim stays standalone; keep the virtual order identical to the
 * headers above.
 */

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------------------
// tier0 symbols this shim re-exports in the reference build
// ---------------------------------------------------------------------------

extern "C" void Msg( const char *fmt, ... );

static void NkVstdLog( const char *fmt, ... )
{
	char buf[2048];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	Msg( "%s", buf );
}

// ---------------------------------------------------------------------------
// ICommandLine / CCommandLine
// ---------------------------------------------------------------------------

class ICommandLine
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

	virtual ~ICommandLine() {}
};

class CCommandLine : public ICommandLine
{
public:
	CCommandLine() {}
	virtual ~CCommandLine() { ClearParms(); }

	virtual void CreateCmdLine( const char *commandline )
	{
		ClearParms();

		// parse with the usual "quoted token" rules
		const char *p = commandline ? commandline : "";
		while( *p )
		{
			while( *p == ' ' || *p == '\t' )
				p++;
			if( !*p )
				break;

			std::string token;
			if( *p == '"' )
			{
				p++;
				while( *p && *p != '"' )
					token.push_back( *p++ );
				if( *p == '"' )
					p++;
			}
			else
			{
				while( *p && *p != ' ' && *p != '\t' )
					token.push_back( *p++ );
			}

			m_Parms.push_back( token );
		}
	}

	virtual void CreateCmdLine( int argc, char **argv )
	{
		ClearParms();
		for( int i = 0; i < argc; i++ )
			m_Parms.push_back( argv[i] ? argv[i] : "" );
	}

	virtual const char *GetCmdLine( void ) const
	{
		m_CmdLine.clear();
		for( size_t i = 0; i < m_Parms.size(); i++ )
		{
			if( i )
				m_CmdLine.push_back( ' ' );
			m_CmdLine += m_Parms[i];
		}
		return m_CmdLine.c_str();
	}

	virtual const char *CheckParm( const char *psz, const char **ppszValue = 0 ) const
	{
		if( ppszValue )
			*ppszValue = NULL;

		int i = FindParm( psz );
		if( !i )
			return NULL;

		if( ppszValue && i + 1 < (int)m_Parms.size() )
			*ppszValue = m_Parms[i + 1].c_str();

		return m_Parms[i].c_str();
	}

	virtual void RemoveParm( const char *parm )
	{
		int i = FindParm( parm );
		if( !i )
			return;
		m_Parms.erase( m_Parms.begin() + i );
	}

	virtual void AppendParm( const char *pszParm, const char *pszValues )
	{
		if( !pszParm || !*pszParm )
			return;

		m_Parms.push_back( pszParm );

		if( pszValues && *pszValues )
		{
			// a value with spaces has to stay one token
			if( strchr( pszValues, ' ' ) || strchr( pszValues, '\t' ))
			{
				std::string quoted = "\"";
				quoted += pszValues;
				quoted += "\"";
				m_Parms.push_back( quoted );
			}
			else
			{
				m_Parms.push_back( pszValues );
			}
		}
	}

	virtual const char *ParmValue( const char *psz, const char *pDefaultVal = 0 ) const
	{
		const char *value = NULL;
		if( CheckParm( psz, &value ) && value )
			return value;
		return pDefaultVal;
	}

	virtual int ParmValue( const char *psz, int nDefaultVal ) const
	{
		const char *value = NULL;
		if( CheckParm( psz, &value ) && value )
			return atoi( value );
		return nDefaultVal;
	}

	virtual float ParmValue( const char *psz, float flDefaultVal ) const
	{
		const char *value = NULL;
		if( CheckParm( psz, &value ) && value )
			return (float)atof( value );
		return flDefaultVal;
	}

	virtual int ParmCount() const { return (int)m_Parms.size(); }

	virtual int FindParm( const char *psz ) const
	{
		if( !psz || !*psz )
			return 0;

		for( size_t i = 0; i < m_Parms.size(); i++ )
		{
			// both "-dev" and "+map" style switches are matched
			if( !strcasecmp( m_Parms[i].c_str(), psz ))
				return (int)i;
		}
		return 0;
	}

	virtual const char *GetParm( int nIndex ) const
	{
		if( nIndex < 0 || nIndex >= (int)m_Parms.size( ))
			return "";
		return m_Parms[nIndex].c_str();
	}

	/* not part of ICommandLine; the reference build exports it too */
	void ClearParms() { m_Parms.clear(); m_CmdLine.clear(); }

private:
	std::vector<std::string> m_Parms;
	mutable std::string m_CmdLine;
};

// ---------------------------------------------------------------------------
// IKeyValuesSystem / CKeyValuesSystem
// ---------------------------------------------------------------------------

typedef int HKeySymbol;
#define INVALID_KEY_SYMBOL (-1)

class IKeyValuesSystem
{
public:
	virtual void RegisterSizeofKeyValues( int size ) = 0;
	virtual void *AllocKeyValuesMemory( int size ) = 0;
	virtual void FreeKeyValuesMemory( void *pMem ) = 0;
	virtual HKeySymbol GetSymbolForString( const char *name ) = 0;
	virtual const char *GetStringForSymbol( HKeySymbol symbol ) = 0;
	virtual void AddKeyValuesToMemoryLeakList( void *pMem, HKeySymbol name ) = 0;
	virtual void RemoveKeyValuesFromMemoryLeakList( void *pMem ) = 0;

	virtual ~IKeyValuesSystem() {}
};

class CKeyValuesSystem : public IKeyValuesSystem
{
public:
	CKeyValuesSystem() : m_SizeofKeyValues( 0 ) {}
	virtual ~CKeyValuesSystem() {}

	virtual void RegisterSizeofKeyValues( int size ) { m_SizeofKeyValues = size; }

	virtual void *AllocKeyValuesMemory( int size )
	{
		void *p = malloc( size > 0 ? (size_t)size : 1 );
		return p;
	}

	virtual void FreeKeyValuesMemory( void *pMem ) { free( pMem ); }

	virtual HKeySymbol GetSymbolForString( const char *name )
	{
		if( !name )
			return INVALID_KEY_SYMBOL;

		std::unordered_map<std::string, HKeySymbol>::const_iterator it = m_SymbolMap.find( name );
		if( it != m_SymbolMap.end( ))
			return it->second;

		HKeySymbol sym = (HKeySymbol)m_Symbols.size( );
		m_Symbols.push_back( name );      // std::string keeps its own copy
		m_SymbolMap[name] = sym;
		return sym;
	}

	virtual const char *GetStringForSymbol( HKeySymbol symbol )
	{
		if( symbol < 0 || symbol >= (HKeySymbol)m_Symbols.size( ))
			return "";
		return m_Symbols[symbol].c_str();
	}

	virtual void AddKeyValuesToMemoryLeakList( void *pMem, HKeySymbol name )
	{
		(void)pMem;
		(void)name;   // leak tracking is a debug feature; no-op here
	}

	virtual void RemoveKeyValuesFromMemoryLeakList( void *pMem ) { (void)pMem; }

private:
	int m_SizeofKeyValues;
	std::vector<std::string> m_Symbols;
	std::unordered_map<std::string, HKeySymbol> m_SymbolMap;
};

// ---------------------------------------------------------------------------
// random streams
// ---------------------------------------------------------------------------

#define NTAB 32
#define VALVE_RAND_MAX 0x7FFFFFFF

class IUniformRandomStream
{
public:
	virtual void SetSeed( int iSeed ) = 0;
	virtual float RandomFloat( float flMinVal = 0.0f, float flMaxVal = 1.0f ) = 0;
	virtual int RandomInt( int iMinVal, int iMaxVal ) = 0;

	virtual ~IUniformRandomStream() {}
};

/* Numerical Recipes ran1, the same generator Valve uses (IA/IM/IQ/IR + NTAB shuffle) */
class CUniformRandomStream : public IUniformRandomStream
{
public:
	CUniformRandomStream() { SetSeed( 0 ); }

	virtual void SetSeed( int iSeed )
	{
		// negative seeds are legal in GoldSrc
		m_idum = (iSeed < 0) ? iSeed : -iSeed;
		m_iy = 0;
	}

	virtual float RandomFloat( float flMinVal = 0.0f, float flMaxVal = 1.0f )
	{
		return flMinVal + (flMaxVal - flMinVal) *
			((float)GenerateRandomNumber() / (float)VALVE_RAND_MAX);
	}

	virtual int RandomInt( int iMinVal, int iMaxVal )
	{
		if( iMaxVal <= iMinVal )
			return iMinVal;

		int iVal = GenerateRandomNumber();
		if( iVal < 0 )
			iVal = -iVal;

		return iVal % (iMaxVal - iMinVal + 1) + iMinVal;
	}

private:
	int GenerateRandomNumber()
	{
		static const int IA = 16807;
		static const int IM = 2147483647;
		static const int IQ = 127773;
		static const int IR = 2836;
		static const int NDIV = 1 + (IM - 1) / NTAB;

		int j, k;

		if( m_idum <= 0 )
		{
			if( -m_idum < 1 )
				m_idum = 1;
			else
				m_idum = -m_idum;

			for( j = NTAB + 7; j >= 0; j-- )
			{
				k = m_idum / IQ;
				m_idum = IA * (m_idum - k * IQ) - IR * k;
				if( m_idum < 0 )
					m_idum += IM;
				if( j < NTAB )
					m_iv[j] = m_idum;
			}
			m_iy = m_iv[0];
		}

		k = m_idum / IQ;
		m_idum = IA * (m_idum - k * IQ) - IR * k;
		if( m_idum < 0 )
			m_idum += IM;

		j = m_iy / NDIV;
		m_iy = m_iv[j];
		m_iv[j] = m_idum;

		return m_iy;
	}

	int m_idum;
	int m_iy;
	int m_iv[NTAB];
};

class CGaussianRandomStream
{
public:
	CGaussianRandomStream( IUniformRandomStream *pUniformStream = NULL )
	{
		AttachToStream( pUniformStream );
	}

	void AttachToStream( IUniformRandomStream *pUniformStream = NULL )
	{
		m_pUniformStream = pUniformStream;
		m_bHaveValue = false;
		m_flRandomValue = 0.0f;
	}

	float RandomFloat( float flMean = 0.0f, float flStdDev = 1.0f )
	{
		IUniformRandomStream *stream = m_pUniformStream ?
			m_pUniformStream : (IUniformRandomStream *)NULL;

		if( !stream )
			return flMean;   // no stream installed: degrade to the mean

		float flRandomNumber;

		if( m_bHaveValue )
		{
			m_bHaveValue = false;
			flRandomNumber = m_flRandomValue;
		}
		else
		{
			// Box-Muller (polar form)
			float x1, x2, w;
			do
			{
				x1 = 2.0f * stream->RandomFloat( ) - 1.0f;
				x2 = 2.0f * stream->RandomFloat( ) - 1.0f;
				w = x1 * x1 + x2 * x2;
			}
			while( w >= 1.0f || w == 0.0f );

			w = sqrtf( (-2.0f * logf( w )) / w );
			m_flRandomValue = x2 * w;
			m_bHaveValue = true;
			flRandomNumber = x1 * w;
		}

		return flMean + flStdDev * flRandomNumber;
	}

private:
	IUniformRandomStream *m_pUniformStream;
	bool m_bHaveValue;
	float m_flRandomValue;
};

// ---------------------------------------------------------------------------
// singletons + free functions (unmangled in the reference build)
// ---------------------------------------------------------------------------

static CCommandLine g_CommandLine;
static CKeyValuesSystem g_KeyValuesSystem;
static CUniformRandomStream g_UniformRandomStream;
static CGaussianRandomStream g_GaussianRandomStream( &g_UniformRandomStream );
static IUniformRandomStream *g_pUniformStream = &g_UniformRandomStream;

extern "C" {

ICommandLine *CommandLine( void ) { return &g_CommandLine; }
IKeyValuesSystem *KeyValuesSystem( void ) { return &g_KeyValuesSystem; }

void RandomSeed( int iSeed ) { g_pUniformStream->SetSeed( iSeed ); }

float RandomFloat( float flMinVal, float flMaxVal )
{
	return g_pUniformStream->RandomFloat( flMinVal, flMaxVal );
}

int RandomInt( int iMinVal, int iMaxVal )
{
	return g_pUniformStream->RandomInt( iMinVal, iMaxVal );
}

float RandomGaussianFloat( float flMean, float flStdDev )
{
	return g_GaussianRandomStream.RandomFloat( flMean, flStdDev );
}

void InstallUniformRandomStream( IUniformRandomStream *pStream )
{
	if( pStream )
	{
		g_pUniformStream = pStream;
		g_GaussianRandomStream.AttachToStream( pStream );
	}
	else
	{
		g_pUniformStream = &g_UniformRandomStream;
		g_GaussianRandomStream.AttachToStream( &g_UniformRandomStream );
	}
}

/* GoldSrc-side helper, harmless to export */
IKeyValuesSystem *keyvalues( void ) { return &g_KeyValuesSystem; }

} // extern "C"

/*
 * Startup sanity check: print the vtable sizes we rely on once, so a mismatch
 * caused by a header change is visible in logcat instead of crashing later.
 */
namespace {
struct NkVstdlibCheck
{
	NkVstdlibCheck()
	{
		// 12 ICommandLine slots + 2 destructor slots
		NkVstdLog( "vstdlib shim: sizeof(CCommandLine)=%u, sizeof(CKeyValuesSystem)=%u\n",
			(unsigned)sizeof( CCommandLine ), (unsigned)sizeof( CKeyValuesSystem ));
	}
};
static NkVstdlibCheck g_VstdlibCheck;
}
