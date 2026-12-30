package io.github.martchus.pianobooster;

import android.app.DownloadManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.HapticFeedbackConstants;
import android.view.View;

import androidx.core.content.ContextCompat;

import org.qtproject.qt.android.bindings.QtActivity;

import java.io.File;
import java.util.ArrayList;

public class Activity extends QtActivity {
    private static final String TAG = "PianoBoosterActivity";

    private BroadcastReceiver m_downloadReceiver;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
    }

    @Override
    public void onDestroy() {
        unregisterDownloadReceiver();
        super.onDestroy();
    }

    public boolean performHapticFeedback() {
        View rootView = getWindow().getDecorView().getRootView();
        if (rootView != null) {
            return rootView.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
        }
        return false;
    }

    public String[] getStorageDirectories() {
        ArrayList<String> dirs = new ArrayList<>();
        File internal = getFilesDir();
        if (internal != null) {
            dirs.add(internal.getAbsolutePath());
        }
        File[] externals = ContextCompat.getExternalFilesDirs(getApplicationContext(), null);
        if (externals != null) {
            for (File f : externals) {
                if (f != null) {
                    dirs.add(f.getAbsolutePath());
                }
            }
        }
        return dirs.toArray(new String[0]);
    }

    public boolean downloadSoundFont(String urlStr, String destinationDir, String fileName) {
        try {
            File destDir = new File(destinationDir);
            if (!destDir.exists()) {
                destDir.mkdirs();
            }
            File destFile = new File(destDir, fileName);
            if (destFile.exists()) {
                destFile.delete();
            }

            DownloadManager dm = (DownloadManager) getSystemService(Context.DOWNLOAD_SERVICE);
            if (dm == null) {
                Log.e(TAG, "DownloadManager service not available");
                return false;
            }

            DownloadManager.Request request = new DownloadManager.Request(Uri.parse(urlStr));
            request.setTitle("PianoBooster SoundFont");
            request.setDescription("Downloading " + fileName);
            request.setNotificationVisibility(DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED);
            request.setDestinationUri(Uri.fromFile(destFile));

            final long downloadId = dm.enqueue(request);

            registerDownloadReceiver(downloadId, destFile.getAbsolutePath());
            return true;
        } catch (Exception e) {
            Log.e(TAG, "Failed to start download", e);
            return false;
        }
    }

    private synchronized void registerDownloadReceiver(final long targetId, final String destPath) {
        unregisterDownloadReceiver();
        m_downloadReceiver = new BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent) {
                long id = intent.getLongExtra(DownloadManager.EXTRA_DOWNLOAD_ID, -1);
                if (id == targetId) {
                    DownloadManager dm = (DownloadManager) getSystemService(Context.DOWNLOAD_SERVICE);
                    DownloadManager.Query query = new DownloadManager.Query();
                    query.setFilterById(targetId);
                    boolean success = false;
                    String errorMsg = "";
                    try (Cursor cursor = dm.query(query)) {
                        if (cursor != null && cursor.moveToFirst()) {
                            int status = cursor.getInt(cursor.getColumnIndexOrThrow(DownloadManager.COLUMN_STATUS));
                            if (status == DownloadManager.STATUS_SUCCESSFUL) {
                                success = true;
                            } else if (status == DownloadManager.STATUS_FAILED) {
                                int reason = cursor.getInt(cursor.getColumnIndexOrThrow(DownloadManager.COLUMN_REASON));
                                errorMsg = "Download failed (code " + reason + ")";
                            }
                        }
                    } catch (Exception e) {
                        Log.e(TAG, "Error checking download status", e);
                        errorMsg = e.getMessage();
                    }
                    nativeOnSoundFontDownloadCompleted(destPath, success, errorMsg);
                    unregisterDownloadReceiver();
                }
            }
        };
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            registerReceiver(m_downloadReceiver, new IntentFilter(DownloadManager.ACTION_DOWNLOAD_COMPLETE), Context.RECEIVER_NOT_EXPORTED);
        } else {
            registerReceiver(m_downloadReceiver, new IntentFilter(DownloadManager.ACTION_DOWNLOAD_COMPLETE));
        }
    }

    private synchronized void unregisterDownloadReceiver() {
        if (m_downloadReceiver != null) {
            try {
                unregisterReceiver(m_downloadReceiver);
            } catch (Exception ignored) {
            }
            m_downloadReceiver = null;
        }
    }

    private static native void nativeOnSoundFontDownloadCompleted(String path, boolean success, String error);
}
