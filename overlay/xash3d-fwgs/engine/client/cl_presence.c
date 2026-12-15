/*
cl_presence.c - in-game presence publisher

NextClient feature, ported from the developer's private cl_nk_presenca.c and
renamed to English per docs/NAMING.md. It tells the app shell what the player is
doing: connecting to a server, still playing on it (heartbeat), or leaving.

The shipped engine hands the Java side one percent-encoded query string:

	action=xash_<state>&plataforma=xash_android&session=<hex>&version=<v>
	&endereco=<server>&mapa=<map>[&nick=<name>][&modo=<gamemode>]

with <state> in connect / heartbeat / disconnect. The Java method performs the
actual HTTP request (Android_PresencePost -> presencePost(String)).

One deliberate difference: the developer hardcoded their own backend
(https://nightkillerscs.com/api_presence.php). This port does not ship somebody
else's endpoint, so presence stays dormant until presence_url is set to a
compatible service. The query keys are kept verbatim because they are the wire
contract of that endpoint; everything else follows docs/NAMING.md.

The developer's optional suffixes are only partly recoverable from the binary
(&nick= is present in the shipped strings, &modo= is inferred from the
richpresence_gamemode cvar), so both are appended only when the value is set.
*/
#include "common.h"
#include "client.h"
#include "net_ws.h"
#include "cl_presence.h"

#define PRESENCE_HEARTBEAT_SECONDS	30.0
#define PRESENCE_SESSION_BYTES		16

// Wire contract with the app shell: 0/1 switch and the endpoint base URL.
CVAR_DEFINE_AUTO( nk_presenca, "1", FCVAR_ARCHIVE,
	"publish in-game presence through the app shell (needs presence_url)" );
CVAR_DEFINE_AUTO( presence_url, "", FCVAR_ARCHIVE,
	"presence endpoint base URL; empty keeps presence dormant" );

static struct presence_state_s
{
	char	session[PRESENCE_SESSION_BYTES * 2 + 1];
	char	address[64];
	char	map[64];
	char	gamemode[64];
	double	last_send;
	qboolean	connected;
} presence;

/*
=================
Presence_Encode

Percent-encode one query value the same way the shipped engine does: unreserved
characters pass through, everything else becomes %XX with uppercase hex.
=================
*/
static void Presence_Encode( const char *in, char *out, size_t outsize )
{
	static const char hex[] = "0123456789ABCDEF";
	size_t j = 0;

	if( !in )
		in = "";

	for( ; *in && j + 3 < outsize; in++ )
	{
		unsigned char c = (unsigned char)*in;

		if(( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'z' ) ||
			( c >= 'A' && c <= 'Z' ) || c == '-' || c == '.' || c == '_' || c == '~' )
		{
			out[j++] = c;
		}
		else
		{
			out[j++] = '%';
			out[j++] = hex[c >> 4];
			out[j++] = hex[c & 0xF];
		}
	}

	out[j] = '\0';
}

/*
=================
Presence_Send

Build the query string and hand it to the app shell.
=================
*/
static void Presence_Send( const char *action )
{
	char address[192], map[192], nick[192], gamemode[192];
	char query[768], url[1024];
	const char *base = presence_url.string;
	const char *name = Cvar_VariableString( "name" );
	const char *mode = Cvar_VariableString( "richpresence_gamemode" );

	// no endpoint configured: stay completely silent
	if( COM_StringEmpty( base ))
		return;

	Presence_Encode( presence.address, address, sizeof( address ));
	Presence_Encode( presence.map, map, sizeof( map ));
	Presence_Encode( name, nick, sizeof( nick ));
	Presence_Encode( mode, gamemode, sizeof( gamemode ));

	Q_snprintf( query, sizeof( query ),
		"action=xash_%s&plataforma=xash_android&session=%s&version=%s"
		"&endereco=%s&mapa=%s",
		action, presence.session, XASH_VERSION, address, map );

	if( !COM_StringEmpty( nick ))
	{
		Q_strncat( query, "&nick=", sizeof( query ));
		Q_strncat( query, nick, sizeof( query ));
	}

	if( !COM_StringEmpty( gamemode ))
	{
		Q_strncat( query, "&modo=", sizeof( query ));
		Q_strncat( query, gamemode, sizeof( query ));
	}

	Q_snprintf( url, sizeof( url ), "%s%c%s", base,
		strchr( base, '?' ) ? '&' : '?', query );

#if XASH_ANDROID
	Android_PresencePost( url );
#endif

	presence.last_send = host.realtime;
}

/*
=================
CL_PresenceInit
=================
*/
void CL_PresenceInit( void )
{
	static const char hex[] = "0123456789ABCDEF";
	int i;

	Cvar_RegisterVariable( &nk_presenca );
	Cvar_RegisterVariable( &presence_url );

	memset( &presence, 0, sizeof( presence ));

	// one random session id per engine run, 16 bytes as 32 hex chars
	for( i = 0; i < PRESENCE_SESSION_BYTES; i++ )
	{
		int byte = COM_RandomLong( 0, 255 );

		presence.session[i * 2] = hex[(byte >> 4) & 0xF];
		presence.session[i * 2 + 1] = hex[byte & 0xF];
	}

	presence.session[sizeof( presence.session ) - 1] = '\0';
}

/*
=================
CL_PresenceShutdown

Tell the app shell the player is gone before the client shuts down.
=================
*/
void CL_PresenceShutdown( void )
{
	if( presence.connected )
		Presence_Send( "disconnect" );

	presence.connected = false;
}

/*
=================
CL_PresenceFrame

Called once per client frame. Sends connect on join or when the map/server
changes, heartbeat while playing, and disconnect when leaving or disabling.
=================
*/
void CL_PresenceFrame( void )
{
	char address[64] = "";
	char map[64] = "";
	const char *mode;
	qboolean in_game = false;

	if( nk_presenca.value <= 0.0f || COM_StringEmpty( presence_url.string ))
	{
		if( presence.connected )
			CL_PresenceShutdown();
		return;
	}

	if( cls.state == ca_active )
	{
		const char *s = NET_AdrToString( cls.serveradr );

		if( !COM_StringEmpty( s ))
			Q_strncpy( address, s, sizeof( address ));

		COM_FileBase( clgame.mapname, map, sizeof( map ));
		in_game = !COM_StringEmpty( address );
	}

	if( !in_game )
	{
		if( presence.connected )
			CL_PresenceShutdown();
		return;
	}

	mode = Cvar_VariableString( "richpresence_gamemode" );

	if( !presence.connected || Q_strcmp( address, presence.address ) ||
		Q_strcmp( map, presence.map ) || Q_strcmp( mode, presence.gamemode ))
	{
		Q_strncpy( presence.address, address, sizeof( presence.address ));
		Q_strncpy( presence.map, map, sizeof( presence.map ));
		Q_strncpy( presence.gamemode, mode, sizeof( presence.gamemode ));

		presence.connected = true;
		Presence_Send( "connect" );
		return;
	}

	if( host.realtime - presence.last_send >= PRESENCE_HEARTBEAT_SECONDS )
		Presence_Send( "heartbeat" );
}
