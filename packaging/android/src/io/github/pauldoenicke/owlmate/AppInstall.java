// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.pauldoenicke.owlmate;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.net.Uri;
import android.provider.Settings;

import androidx.core.content.FileProvider;

import java.io.File;

/** Hands a new version of the app to the installer of Android, which asks the user. Called from C++. */
public final class AppInstall
{
    // Zero is a failure, because a call from C++ that does not reach this method also returns zero.
    // Keep them and the signature of install() in line with app/src/update/android_install_call.h.
    public static final int FAILED = 0;
    public static final int HANDED_OVER = 1;
    public static final int NEEDS_PERMISSION = 2;

    private AppInstall()
    {
    }

    /** The file has to be in the folder of the app that the provider of Qt shares, see res/xml/qtprovider_paths.xml. */
    public static int install(Activity activity, String path)
    {
        try {
            // Android asks once whether OwlMate may install apps. Until then it shows its settings for that.
            if (!activity.getPackageManager().canRequestPackageInstalls()) {
                final Intent settings = new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                    Uri.parse("package:" + activity.getPackageName()));
                activity.startActivity(settings);
                return NEEDS_PERMISSION;
            }
            final Uri file = FileProvider.getUriForFile(activity, activity.getPackageName() + ".qtprovider", new File(path));
            final Intent intent = new Intent(Intent.ACTION_VIEW);
            intent.setDataAndType(file, "application/vnd.android.package-archive");
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            activity.startActivity(intent);
            return HANDED_OVER;
        } catch (IllegalArgumentException | ActivityNotFoundException | SecurityException e) {
            return FAILED;
        }
    }
}
