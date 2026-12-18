package com.motonav.prototype

import android.Manifest
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.os.Build
import android.os.IBinder
import androidx.core.app.NotificationCompat
import androidx.core.app.ServiceCompat
import androidx.core.content.ContextCompat

/**
 * Keeps the app's process in the "foreground" while the display is connected, so Android does not freeze it when
 * another app (for example Google Maps) is opened or the screen turns off. It owns nothing itself: the Bluetooth
 * client and the navigation feed live in the process, and this service only keeps that process alive.
 */
class KeepAliveService : Service() {

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val nm = getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT >= 26) {
            nm.createNotificationChannel(
                NotificationChannel(CHANNEL_ID, "MotoNav connection", NotificationManager.IMPORTANCE_LOW)
            )
        }
        val open = PendingIntent.getActivity(
            this, 0,
            Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_NEW_TASK),
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
        )
        val notification = NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
            .setContentTitle("MotoNav")
            .setContentText("Keeping your display connected")
            .setContentIntent(open)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .build()
        try {
            ServiceCompat.startForeground(
                this, NOTIFICATION_ID, notification,
                ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE or ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION,
            )
            NavBridge.log("Background keep-alive is on")
        } catch (e: Exception) {
            NavBridge.log("Could not start the background keep-alive: ${e.message}")
            stopSelf()
        }
        return START_NOT_STICKY   // a killed process has no Bluetooth client to look after, so do not restart empty
    }

    companion object {
        private const val CHANNEL_ID = "motonav_keepalive"
        private const val NOTIFICATION_ID = 1002   // the Navigation SDK uses 1001 for its own guidance notification

        /** Starts it only when the permissions Android requires for these service types are already granted. */
        fun startIfAllowed(context: Context): Boolean {
            fun granted(p: String) = ContextCompat.checkSelfPermission(context, p) == PackageManager.PERMISSION_GRANTED
            val ok = granted(Manifest.permission.ACCESS_FINE_LOCATION) &&
                (Build.VERSION.SDK_INT < 31 || granted(Manifest.permission.BLUETOOTH_CONNECT))
            if (!ok) return false
            return try {
                ContextCompat.startForegroundService(context, Intent(context, KeepAliveService::class.java))
                true
            } catch (e: Exception) {
                NavBridge.log("Could not start the background keep-alive: ${e.message}")
                false
            }
        }

        fun stop(context: Context) {
            context.stopService(Intent(context, KeepAliveService::class.java))
        }
    }
}
