package io.github.ald3b4r4n.etheria.android

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.Uri
import android.os.IBinder
import io.github.ald3b4r4n.etheria.R
import io.github.ald3b4r4n.etheria.core.tr
import kotlin.concurrent.thread

/** Mantém a cópia do jogo rodando com o aplicativo em segundo plano. */
class ImportService : Service() {
    private var running = false

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(NotificationChannel(CHANNEL, tr("Cópia do jogo", "Copia del juego", "Game copy"), NotificationManager.IMPORTANCE_LOW))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val n = Notification.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat_etheria)
            .setContentTitle("Etheria")
            .setContentText(tr("Copiando os arquivos do jogo…", "Copiando los archivos del juego…", "Copying the game files…"))
            .setContentIntent(open).setOngoing(true).setProgress(0, 0, true).build()
        startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC)
        val uri = intent?.data
        if (uri == null) {
            stopSelf()
            return START_NOT_STICKY
        }
        if (running) return START_NOT_STICKY
        running = true
        thread(name = "importar") {
            (application as EtheriaApplication).data.import(uri, intent.getBooleanExtra(FOLDER, false))
            stopForeground(STOP_FOREGROUND_REMOVE)
            stopSelf()
        }
        return START_NOT_STICKY
    }

    /** O sistema limita quanto tempo um serviço destes roda (Android 15+). */
    override fun onTimeout(startId: Int, fgsType: Int) {
        (application as EtheriaApplication).data.cancel()
        stopSelf()
    }

    companion object {
        private const val CHANNEL = "copia"
        private const val FOLDER = "pasta"

        fun start(context: Context, uri: Uri, folder: Boolean) {
            context.startForegroundService(
                Intent(context, ImportService::class.java).setData(uri).putExtra(FOLDER, folder).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION),
            )
        }
    }
}
