package su.xash.cs16client;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.util.Log;

/*
 * NextClient port overlay (docs/CI.md):
 *   Xash3D loads libvgui2_support.so/libGameUI.so/libvgui2.so from the engine
 *   APK's native library directory, not from the CS 1.6 launcher APK. An old
 *   engine APK therefore silently runs the old GameUI even after the client
 *   APK is updated. Refuse to launch with an older engine and tell the user
 *   which APK to install.
 */
final class EngineGuard {
    private static final String TAG = "FreshStrikeEngineGuard";

    /*
     * First FreshStrike CI build containing the new GameUI host stack
     * (workflow run 50335644554, 2026-12-18, app-continuous.apk versionCode
     * 42790979). Any engine built from this repo after that has a higher
     * time-based versionCode.
     */
    static final long MIN_ENGINE_VERSION_CODE = 42790979L;

    private static final String[] ENGINE_PACKAGES = {
        "su.xash.engine.test",
        "su.xash.engine"
    };

    private static final String DOWNLOAD_URL =
        "https://github.com/venomxtreme-cs/freshstrike-private";

    private EngineGuard() {
    }

    static String resolveCompatibleEngine(final Activity activity) {
        PackageManager pm = activity.getPackageManager();
        String bestStalePackage = null;
        long bestStaleCode = -1L;
        String bestStaleName = null;

        for (String pkg : ENGINE_PACKAGES) {
            PackageInfo info;
            try {
                info = pm.getPackageInfo(pkg, 0);
            } catch (PackageManager.NameNotFoundException e) {
                continue;
            }

            long code = versionCode(info);
            Log.i(TAG, "found engine " + pkg + " versionCode=" + code
                    + " versionName=" + (info.versionName != null ? info.versionName : "(null)"));
            if (code >= MIN_ENGINE_VERSION_CODE) {
                Log.i(TAG, "using compatible engine " + pkg);
                return pkg;
            }

            if (bestStalePackage == null || code > bestStaleCode) {
                bestStalePackage = pkg;
                bestStaleCode = code;
                bestStaleName = info.versionName;
            }
        }

        if (bestStalePackage != null) {
            showDialog(activity,
                    "Update Xash3D engine",
                    "This CS 1.6 client requires the FreshStrike Xash3D engine build "
                            + MIN_ENGINE_VERSION_CODE + " or newer, but the installed engine is older.\n\n"
                            + "Installed: " + bestStalePackage + "\n"
                            + "Version: " + bestStaleCode
                            + (bestStaleName != null ? " (" + bestStaleName + ")" : "") + "\n\n"
                            + "Install app-continuous.apk from the same FreshStrike build as "
                            + "app-git-release.apk. Updating only the CS 1.6 client APK cannot update "
                            + "GameUI because the engine APK provides the running GameUI libraries.");
        } else {
            showDialog(activity,
                    "Xash3D engine missing",
                    "This CS 1.6 client needs the FreshStrike Xash3D engine APK.\n\n"
                            + "Install both app-continuous.apk (engine) and app-git-release.apk "
                            + "(CS 1.6 client) from the latest FreshStrike build.");
        }
        return null;
    }

    private static long versionCode(PackageInfo info) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            return info.getLongVersionCode();
        }
        return info.versionCode;
    }

    private static void showDialog(final Activity activity, String title, String message) {
        new AlertDialog.Builder(activity)
                .setTitle(title)
                .setMessage(message)
                .setCancelable(false)
                .setPositiveButton("Open download page", new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int which) {
                        try {
                            activity.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(DOWNLOAD_URL)));
                        } catch (Exception e) {
                            Log.w(TAG, "cannot open download page", e);
                        }
                        activity.finish();
                    }
                })
                .setNegativeButton("Close", new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int which) {
                        activity.finish();
                    }
                })
                .show();
    }
}
