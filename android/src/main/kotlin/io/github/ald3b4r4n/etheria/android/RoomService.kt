package io.github.ald3b4r4n.etheria.android

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.wifi.WifiManager
import android.os.Build
import android.os.IBinder
import io.github.ald3b4r4n.etheria.R
import io.github.ald3b4r4n.etheria.core.tr

/**
 * A sala do jogo em rede vive no processo do aplicativo, e a partida, em outro: enquanto houver uma sala, este serviço
 * impede o sistema de congelar o primeiro, e o Wi-Fi de poupar energia à custa de atraso.
 */
class RoomService : Service() {
    private var wifi: WifiManager.WifiLock? = null
    private var ears: WifiManager.MulticastLock? = null

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(NotificationChannel(CHANNEL, tr("Jogo em rede", "Juego en red", "Online play"), NotificationManager.IMPORTANCE_LOW))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP), PendingIntent.FLAG_IMMUTABLE)
        val n = Notification.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat_etheria)
            .setContentTitle(intent?.getStringExtra(TITLE) ?: "Etheria")
            .setContentText(tr("Sala aberta", "Sala abierta", "Room open"))
            .setContentIntent(open).setOngoing(true).build()
        startForeground(2, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
        if (wifi == null) {
            val mode = if (Build.VERSION.SDK_INT >= 29) WifiManager.WIFI_MODE_FULL_LOW_LATENCY else @Suppress("DEPRECATION") WifiManager.WIFI_MODE_FULL_HIGH_PERF
            wifi = runCatching { getSystemService(WifiManager::class.java).createWifiLock(mode, "etheria:sala").apply { setReferenceCounted(false); acquire() } }.getOrNull()
        }
        if (ears == null) ears = ears(this)
        return START_NOT_STICKY // sem o processo não há sala para manter
    }

    override fun onDestroy() {
        wifi?.release()
        ears?.release()
        super.onDestroy()
    }

    companion object {
        private const val CHANNEL = "sala"
        private const val TITLE = "titulo"

        /** O Wi-Fi joga fora o que vem para todos os aparelhos, como a busca por salas, se ninguém pedir para ouvir. */
        fun ears(context: Context): WifiManager.MulticastLock? = runCatching {
            context.applicationContext.getSystemService(WifiManager::class.java).createMulticastLock("etheria:busca").apply { setReferenceCounted(false); acquire() }
        }.getOrNull()

        fun start(context: Context, title: String) {
            context.startForegroundService(Intent(context, RoomService::class.java).putExtra(TITLE, title))
        }

        fun stop(context: Context) {
            context.stopService(Intent(context, RoomService::class.java))
        }
    }
}
