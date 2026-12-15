/*
cl_hitch.c - frame hitch profiler

NextClient feature, ported from the developer's private cl_nk_tranco.c and
renamed to English per docs/NAMING.md. The cvar and the log file keep their
original names and values because users' configs and existing installs already
use them:

	nk_tranco_log 0	off (default)
	nk_tranco_log 1	append hitches and 30 s summaries to nk_trancos.log
	nk_tranco_log 2	same as 1, and echo every line to the console

A hitch is a client frame that took longer than HITCH_SLOW_FRAME_MS to reach the
next frame. The interval is measured between successive Host_ClientFrame() calls,
so it includes the frame timer wait and matches what the player actually feels.
The line also reports the window average and how much of the frame the engine
itself spent working, which separates "the engine is slow" from "the platform is
waiting".

The developer's build also split each frame into named stages
(cl_nk_tranco.c: NK_Tranco_Marca + nk_tranco_nomes). That stage table is not
reconstructed here: it needs instrumentation at a dozen points inside
Host_ClientFrame and the names are not recoverable from the shipped binary, so
this port reports the frame interval and the engine work time instead.
*/
#include "common.h"
#include "client.h"
#include "cl_hitch.h"

#define HITCH_LOG_NAME		"nk_trancos.log"
#define HITCH_SLOW_FRAME_MS	25.0	// a frame slower than this counts as a hitch
#define HITCH_REPORT_SECONDS	30.0	// summary interval
#define HITCH_STALL_MS		5000.0	// longer than this is a load or pause, not a hitch
#define HITCH_OPEN_RETRY	5.0	// seconds to wait before retrying a failed FS_Open

CVAR_DEFINE_AUTO( nk_tranco_log, "0", FCVAR_ARCHIVE,
	"frame hitch meter: 1 = write nk_trancos.log, 2 = also echo to the console, 0 = off" );

static struct hitch_state_s
{
	file_t	*file;		// open log, NULL while disabled
	double	last_frame;	// Platform_DoubleTime() of the previous frame
	double	work_start;	// start of the current engine frame
	double	window_start;	// start of the current summary window
	double	next_open;	// earliest retry after a failed FS_Open
	int	frames;		// frames measured in this window
	int	hitches;	// frames slower than HITCH_SLOW_FRAME_MS
	double	busy_ms;	// summed engine frame time in this window
	double	last_busy_ms;	// engine frame time of the previous frame
	double	worst_ms;	// slowest frame in this window
} hitch;

/*
=================
Hitch_Emit

Write one profiler line to the log and, in mode 2, to the console.
=================
*/
static void Hitch_Emit( const char *fmt, ... )
{
	va_list	argptr;
	char	text[MAX_PRINT_MSG];

	if( !hitch.file )
		return;

	va_start( argptr, fmt );
	Q_vsnprintf( text, sizeof( text ), fmt, argptr );
	va_end( argptr );

	FS_Printf( hitch.file, "%s", text );

	if( nk_tranco_log.value >= 2.0f )
		Con_Printf( "%s", text );
}

/*
=================
Hitch_Open

Attach to the log and start a fresh window.
=================
*/
static qboolean Hitch_Open( void )
{
	hitch.file = FS_Open( HITCH_LOG_NAME, "a", false );

	if( !hitch.file )
	{
		hitch.next_open = Platform_DoubleTime() + HITCH_OPEN_RETRY;
		return false;
	}

	hitch.last_frame = 0.0;
	hitch.last_busy_ms = 0.0;
	hitch.window_start = Platform_DoubleTime();
	hitch.frames = 0;
	hitch.hitches = 0;
	hitch.busy_ms = 0.0;
	hitch.worst_ms = 0.0;

	Hitch_Emit( "=== hitch profiler attached at t=%.2fs ===\n", host.realtime );

	return true;
}

/*
=================
Hitch_Close
=================
*/
static void Hitch_Close( void )
{
	if( !hitch.file )
		return;

	Hitch_Emit( "=== hitch profiler detached at t=%.2fs ===\n", host.realtime );
	FS_Close( hitch.file );
	hitch.file = NULL;
	hitch.last_frame = 0.0;
	hitch.last_busy_ms = 0.0;
}

/*
=================
Hitch_Report

Write the 30 second summary and reset the window.
=================
*/
static void Hitch_Report( void )
{
	double now = Platform_DoubleTime();
	double window = now - hitch.window_start;
	double avg_ms, busy_avg;

	if( window < HITCH_REPORT_SECONDS || hitch.frames == 0 )
		return;

	avg_ms = window * 1000.0 / hitch.frames;
	busy_avg = hitch.busy_ms / hitch.frames;

	Hitch_Emit( "[t=%.2fs] summary %.0fs: avg %.1f fps (%.1f ms), worst frame %.1f ms "
		"(%.0f fps), hitches %d (>%.0f ms), engine avg %.1f ms\n",
		host.realtime, window,
		avg_ms > 0.0 ? 1000.0 / avg_ms : 0.0, avg_ms,
		hitch.worst_ms, hitch.worst_ms > 0.0 ? 1000.0 / hitch.worst_ms : 0.0,
		hitch.hitches, HITCH_SLOW_FRAME_MS, busy_avg );

	hitch.window_start = now;
	hitch.frames = 0;
	hitch.hitches = 0;
	hitch.busy_ms = 0.0;
	hitch.worst_ms = 0.0;
}

/*
=================
Hitch_Init
=================
*/
void Hitch_Init( void )
{
	memset( &hitch, 0, sizeof( hitch ));
	Cvar_RegisterVariable( &nk_tranco_log );
}

/*
=================
Hitch_Shutdown
=================
*/
void Hitch_Shutdown( void )
{
	Hitch_Close();
}

/*
=================
Hitch_Begin

Called at the top of every client frame. Measures the interval since the
previous frame, which is the number the player perceives as stutter.
=================
*/
void Hitch_Begin( void )
{
	double now, frame_ms, avg_ms;

	if( nk_tranco_log.value <= 0.0f )
	{
		Hitch_Close();
		return;
	}

	now = Platform_DoubleTime();

	if( !hitch.file && now >= hitch.next_open )
		Hitch_Open();

	if( !hitch.file )
		return;

	if( hitch.last_frame > 0.0 )
	{
		frame_ms = ( now - hitch.last_frame ) * 1000.0;

		if( frame_ms >= HITCH_STALL_MS )
		{
			// map load, pause menu or alt-tab: restart the window instead of
			// reporting a multi-second "hitch" that the user did not feel
			hitch.window_start = now;
			hitch.frames = 0;
			hitch.hitches = 0;
			hitch.busy_ms = 0.0;
			hitch.worst_ms = 0.0;
		}
		else
		{
			hitch.frames++;

			if( frame_ms > hitch.worst_ms )
				hitch.worst_ms = frame_ms;

			if( frame_ms >= HITCH_SLOW_FRAME_MS )
			{
				hitch.hitches++;
				avg_ms = hitch.frames > 0 ? ( now - hitch.window_start ) * 1000.0 / hitch.frames : 0.0;

				Hitch_Emit( "[t=%.2fs] hitch %.1f ms (%.0f fps; avg %.1f ms = %.0f fps) "
					"| engine previous %.1f ms\n",
					host.realtime, frame_ms,
					frame_ms > 0.0 ? 1000.0 / frame_ms : 0.0,
					avg_ms, avg_ms > 0.0 ? 1000.0 / avg_ms : 0.0,
					hitch.last_busy_ms );
			}
		}
	}

	hitch.last_frame = now;
	hitch.work_start = now;
}

/*
=================
Hitch_End

Called at the bottom of the same frame. The work time is what the engine spent
inside the frame; the difference to the frame interval is the timer wait and the
platform's own overhead.
=================
*/
void Hitch_End( void )
{
	if( !hitch.file )
		return;

	hitch.last_busy_ms = ( Platform_DoubleTime() - hitch.work_start ) * 1000.0;
	hitch.busy_ms += hitch.last_busy_ms;
	Hitch_Report();
}
