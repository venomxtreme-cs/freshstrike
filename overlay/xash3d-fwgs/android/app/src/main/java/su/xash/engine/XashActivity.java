package su.xash.engine;

/*
 * NextClient overlay delta (docs/ENGINE_PATCHES.md):
 *   - presencePost(String): background HTTP GET for the engine's presence publisher
 *   - restartGame(): relaunch the activity in a fresh process
 * Everything else is stock FWGS at the pinned commit. The developer's MOTD hooks
 * are deliberately not ported (see docs/NAMING.md / ENGINE_PATCHES.md).
 */

import android.annotation.SuppressLint;
import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.res.AssetManager;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings.Secure;
import android.util.Log;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.DisplayCutout;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import su.xash.engine.util.CrashReports;
import su.xash.engine.util.Prefs;
import su.xash.engine.util.SoftKeyboardPan;

import java.io.File;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Arrays;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class XashActivity extends SDLActivity {
	private boolean mUseVolumeKeys;
	private volatile float[] mWindowInsets = new float[4];
	private String mPackageName;
	private static final String TAG = "XashActivity";
	private static final int PRESENCE_TIMEOUT_MS = 5000;
	private ExecutorService mPresenceExecutor;

	@Override
	protected void onCreate(Bundle savedInstanceState) {
		// NextClient overlay: request landscape before SDLActivity creates its
		// window/surface, so the first EGL surface is built for the final
		// orientation instead of being destroyed by a later rotation.
		setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
		super.onCreate(savedInstanceState);
		if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
			//getWindow().addFlags(WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES);
			getWindow().getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
		}

		SoftKeyboardPan.assistActivity(this);

		// mSurface is null if SDL failed to start and shows its error dialog
		if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P && mSurface != null) {
			mSurface.setOnApplyWindowInsetsListener((view, insets) -> {
				updateWindowInsets(view, insets);
				return insets;
			});
			mSurface.addOnLayoutChangeListener((view, l, t, r, b, ol, ot, or, ob) ->
				updateWindowInsets(view, view.getRootWindowInsets()));
			mSurface.requestApplyInsets();
		}
	}

	// JNI reads a snapshot; all View access stays on Android's UI thread.
	private float[] getWindowInsets() {
		return mWindowInsets;
	}

	// NextClient: presence update hook, called from the engine thread with a
	// fully formed query URL. A single background worker drains requests in the
	// order they were queued (connect, heartbeat, disconnect) so the engine frame
	// is never blocked on the network.
	private synchronized void presencePost(final String urlText) {
		if (urlText == null || urlText.isEmpty())
			return;

		if (mPresenceExecutor == null) {
			mPresenceExecutor = Executors.newSingleThreadExecutor(r -> {
				Thread t = new Thread(r, "xash-presence");
				t.setDaemon(true);
				return t;
			});
		}

		mPresenceExecutor.execute(() -> postPresence(urlText));
	}

	private static void postPresence(String urlText) {
		HttpURLConnection conn = null;
		try {
			URL url = new URL(urlText);
			String protocol = url.getProtocol();
			if (!"http".equals(protocol) && !"https".equals(protocol))
				return;

			conn = (HttpURLConnection)url.openConnection();
			conn.setConnectTimeout(PRESENCE_TIMEOUT_MS);
			conn.setReadTimeout(PRESENCE_TIMEOUT_MS);
			conn.setRequestMethod("GET");
			conn.setUseCaches(false);

			int code = conn.getResponseCode();
			InputStream in = code >= 400 ? conn.getErrorStream() : conn.getInputStream();
			if (in != null) {
				byte[] buf = new byte[256];
				while (in.read(buf) != -1) {
					// drain the small response so the connection can be reused
				}
				in.close();
			}
		} catch (Exception e) {
			Log.w(TAG, "presence update failed", e);
		} finally {
			if (conn != null)
				conn.disconnect();
		}
	}

	// NextClient: cold-restart the engine. The engine calls this from native
	// code when a setting needs a fresh start. A pending alarm relaunches the
	// same launch intent after this process exits, so the new process loads
	// SDL and the engine libraries from scratch instead of reusing native state.
	private void restartGame() {
		runOnUiThread(() -> {
			try {
				Intent intent = getIntent();
				if (intent == null)
					intent = new Intent(this, XashActivity.class);
				intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
				int flags = PendingIntent.FLAG_CANCEL_CURRENT;
				if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M)
					flags |= PendingIntent.FLAG_IMMUTABLE;
				PendingIntent pending = PendingIntent.getActivity(this, 0, intent, flags);
				AlarmManager alarms = (AlarmManager)getSystemService(Context.ALARM_SERVICE);
				if (alarms != null)
					alarms.set(AlarmManager.RTC, System.currentTimeMillis() + 300, pending);
			} catch (Exception e) {
				Log.w(TAG, "restart scheduling failed", e);
			}
			finish();
			Runtime.getRuntime().exit(0);
		});
	}

	private void updateWindowInsets(View surface, WindowInsets insets) {
		if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P)
			return;

		if (insets == null || surface.getWidth() <= 0 || surface.getHeight() <= 0)
			return;

		// Only the display cutout: system bars are hidden in immersive mode and reporting them while they're swiped in would shift the whole layout.
		int left = 0, top = 0, right = 0, bottom = 0;
		DisplayCutout cutout = insets.getDisplayCutout();
		if (cutout != null) {
			left = cutout.getSafeInsetLeft();
			top = cutout.getSafeInsetTop();
			right = cutout.getSafeInsetRight();
			bottom = cutout.getSafeInsetBottom();
		}
		float width = surface.getWidth(), height = surface.getHeight();
		mWindowInsets = new float[] { left / width, top / height, right / width, bottom / height };
	}

	@Override
	public void onDestroy() {
		super.onDestroy();

		// Now that we don't exit from native code, we need to exit here, resetting
		// application state (actually global variables that we don't cleanup on exit)
		//
		// When the issue with global variables will be resolved, remove that exit() call
		System.exit(0);
	}

	@Override
	protected String[] getLibraries() {
		return new String[]{"SDL2", "xash"};
	}

	@SuppressLint("HardwareIds")
	private String getAndroidID() {
		return Secure.getString(getContentResolver(), Secure.ANDROID_ID);
	}

	@SuppressLint("ApplySharedPref")
	private void saveAndroidID(String id) {
		getSharedPreferences("xash_preferences", MODE_PRIVATE).edit().putString("xash_id", id).commit();
	}

	private String loadAndroidID() {
		return getSharedPreferences("xash_preferences", MODE_PRIVATE).getString("xash_id", "");
	}

	@Override
	public String getCallingPackage() {
		if (mPackageName != null) {
			return mPackageName;
		}

		return super.getCallingPackage();
	}

	private AssetManager getAssets(boolean isEngine) {
		AssetManager am = null;

		if (isEngine) {
			am = getAssets();
		} else {
			try {
				am = getPackageManager().getResourcesForApplication(getCallingPackage()).getAssets();
			} catch (Exception e) {
				Log.e(TAG, "Unable to load mod assets!");
				e.printStackTrace();
			}
		}

		return am;
	}

	private String[] getAssetsList(boolean isEngine, String path) {
		AssetManager am = getAssets(isEngine);

		try {
			return am.list(path);
		} catch (Exception e) {
			e.printStackTrace();
		}

		return new String[]{};
	}

	@Override
	public boolean dispatchKeyEvent(KeyEvent event) {
		if (SDLActivity.mBrokenLibraries) {
			return false;
		}

		int keyCode = event.getKeyCode();
		if (!mUseVolumeKeys) {
			if (keyCode == KeyEvent.KEYCODE_VOLUME_DOWN || keyCode == KeyEvent.KEYCODE_VOLUME_UP || keyCode == KeyEvent.KEYCODE_CAMERA || keyCode == KeyEvent.KEYCODE_ZOOM_IN || keyCode == KeyEvent.KEYCODE_ZOOM_OUT) {
				return false;
			}
		}

		return getWindow().superDispatchKeyEvent(event);
	}

	private static void appendStringExtra(StringBuilder sb, Intent intent, String key) {
		String value = intent.getStringExtra(key);
		if (value != null)
			sb.append("  ").append(key).append(" = ").append(value).append('\n');
	}

	// record intent info, so that it could be consumed later for crash reporting
	private void recordLaunchInfo() {
		// do not overwrite current launch info with pending crash log, shouldn't happen but might
		File pendingCrash = new File(getFilesDir(), "crashes/" + CrashReports.STACKTRACE_NAME);
		if (pendingCrash.exists() && pendingCrash.length() > 0)
			return;

		// write Android version, fingerprint, supported abis, etc
		CrashReports.writeSystemInfo(this);

		// now create intent info and pass it to crash reporting
		Intent intent = getIntent();
		if (intent == null)
			return;
		StringBuilder sb = new StringBuilder();
		sb.append("Action: ").append(intent.getAction()).append('\n');
		sb.append("Data: ").append(intent.getDataString()).append('\n');
		sb.append("Calling package: ").append(getCallingPackage()).append('\n');
		sb.append("Extras:\n");
		// only write intent extras that we care about
		appendStringExtra(sb, intent, "gamedir");
		appendStringExtra(sb, intent, "gamelibdir");
		appendStringExtra(sb, intent, "pakfile");
		appendStringExtra(sb, intent, "basedir");
		appendStringExtra(sb, intent, "package");
		appendStringExtra(sb, intent, "argv");
		sb.append("  usevolume = ").append(intent.getBooleanExtra("usevolume", false)).append('\n');
		String[] env = intent.getStringArrayExtra("env");
		if (env != null)
			sb.append("  env = ").append(Arrays.toString(env)).append('\n');
		CrashReports.writeIntentInfo(this, sb.toString());
	}

	// TODO: REMOVE LATER, temporary launchers support?
	@Override
	protected String[] getArguments() {
		File crashDir = new File(getFilesDir(), "crashes");
		crashDir.mkdirs();
		nativeSetenv("XASH3D_CRASH_DIR", crashDir.getAbsolutePath());

		recordLaunchInfo();

		String gamedir = getIntent().getStringExtra("gamedir");
		if (gamedir == null) gamedir = "valve";
		nativeSetenv("XASH3D_GAME", gamedir);

		String gamelibdir = getIntent().getStringExtra("gamelibdir");
		if (gamelibdir != null) nativeSetenv("XASH3D_GAMELIBDIR", gamelibdir);

		// Engine APK's own native library directory. It carries the engine's
		// filesystem/VGUI host libraries and our NextClient runtime copies, so
		// resolve those from here before looking in the launcher (game) APK.
		String enginelibdir = getApplicationInfo().nativeLibraryDir;
		if (enginelibdir != null) nativeSetenv("XASH3D_ENGINELIBDIR", enginelibdir);


		String rodir = System.getenv("XASH3D_RODIR");
		if (rodir == null) {
			// FIXME: we are using rodir as a supplier for downloaded game libraries
			rodir = getFilesDir().getAbsolutePath() + "/gamelibs";
			nativeSetenv("XASH3D_RODIR", rodir);
		}
		Log.i(TAG, "XASH3D_RODIR = " + rodir);

		String pakfile = getIntent().getStringExtra("pakfile");
		if (pakfile != null) nativeSetenv("XASH3D_EXTRAS_PAK2", pakfile);

		// Not started from the library, use the location from settings
		String basedir = getIntent().getStringExtra("basedir");
		if (basedir == null) {
			basedir = Prefs.getGamePath(this).getAbsolutePath();
		}
		nativeSetenv("XASH3D_BASEDIR", basedir);

		mUseVolumeKeys = getIntent().getBooleanExtra("usevolume", false);
		mPackageName = getIntent().getStringExtra("package");

		String[] env = getIntent().getStringArrayExtra("env");
		if (env != null) {
			for (int i = 0; i < env.length; i += 2)
				nativeSetenv(env[i], env[i + 1]);
		}

		String argv = getIntent().getStringExtra("argv");
		if (argv == null) argv = "-console -log";

		return argv.split(" ");
	}
}
