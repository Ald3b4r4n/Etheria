package io.github.ald3b4r4n.etheria.android

import android.app.Application
import android.net.Uri
import android.provider.DocumentsContract
import io.github.ald3b4r4n.etheria.BuildConfig
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.Format
import io.github.ald3b4r4n.etheria.core.GameFolder
import io.github.ald3b4r4n.etheria.core.Workspace
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.game.Engine
import io.github.ald3b4r4n.etheria.ui.DataState
import java.io.File
import java.io.IOException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.launch

class EtheriaApplication : Application() {
    val data by lazy { GameData(this) }
}

/** Os arquivos do jogo: a cópia para dentro do aplicativo e o catálogo de mapas e raças. */
class GameData(private val app: Application) {
    private val store = Store(app)
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    val state = MutableStateFlow<DataState>(DataState.Working(tr("Abrindo", "Abriendo", "Opening"), "", null))

    @Volatile private var cancelled = false
    @Volatile private var importing = false

    init {
        refresh()
    }

    /** Lê o que já existe; refaz o catálogo se o aplicativo ou os mods mudaram. */
    fun refresh() {
        if (importing) return
        scope.launch { if (!importing) state.value = runCatching { open() }.getOrElse { DataState.Failed(it.message ?: it.toString()) } }
    }

    private fun open(): DataState {
        if (!store.marker.isFile || !GameFolder.isGame(store.gameDir)) return DataState.Missing
        val work = Workspace(store.userDir)
        val stamp = "${BuildConfig.VERSION_CODE} ${work.mods.stamp()}"
        var catalog = if (store.catalogStamp.isFile && store.catalogStamp.readText() == stamp) Catalog.load(store.catalogDir, work.maps) else null
        if (catalog == null) {
            state.value = DataState.Working(tr("Lendo mapas e raças", "Leyendo mapas y razas", "Reading maps and races"), tr("Leva poucos segundos", "Tarda pocos segundos", "Takes a few seconds"), null)
            store.catalogDir.deleteRecursively()
            store.catalogDir.mkdirs()
            val error = Engine.exportCatalog(store.gameDir.absolutePath, store.userDir.absolutePath, store.catalogDir.absolutePath)
            if (error.isNotEmpty()) return DataState.Failed(tr("Os arquivos do jogo não foram reconhecidos: $error", "No se reconocieron los archivos del juego: $error", "The game files were not recognised: $error"))
            catalog = Catalog.load(store.catalogDir, work.maps) ?: return DataState.Failed(tr("Nenhum mapa encontrado", "No se encontró ningún mapa", "No maps found"))
            store.catalogStamp.writeText(stamp)
        }
        return DataState.Ready(catalog, store.marker.readText().trim().toLongOrNull() ?: 0, tr("Memória interna do aplicativo", "Memoria interna de la aplicación", "App internal storage"), store.gameDir)
    }

    fun cancel() {
        cancelled = true
    }

    fun remove() {
        scope.launch {
            store.marker.delete()
            store.gameDir.deleteRecursively()
            store.catalogDir.deleteRecursively()
            refresh()
        }
    }

    /** Copia a pasta ou o .zip escolhido. Roda dentro do [ImportService]. */
    fun import(uri: Uri, folder: Boolean) {
        importing = true
        cancelled = false
        val title = tr("Copiando o jogo", "Copiando el juego", "Copying the game")
        // Por cima de uma cópia que já funciona, a pasta traz só o que falta; se algo der errado, a cópia continua.
        val before = store.marker.takeIf { folder && it.isFile && GameFolder.isGame(store.gameDir) }?.readText()
        try {
            state.value = DataState.Working(title, tr("Olhando os arquivos…", "Revisando los archivos…", "Looking at the files…"), null)
            if (before == null) {
                store.marker.delete()
                store.gameDir.deleteRecursively()
            }
            store.catalogDir.deleteRecursively()
            store.gameDir.mkdirs()
            if (folder) copyFolder(uri, title) else {
                val size = app.contentResolver.openAssetFileDescriptor(uri, "r")?.use { it.length } ?: 0
                val input = app.contentResolver.openInputStream(uri) ?: throw IOException(tr("Não foi possível abrir o arquivo", "No se pudo abrir el archivo", "Could not open the file"))
                GameFolder.extractZip(input.buffered(1 shl 20), store.gameDir, size, { cancelled }) { p, name -> state.value = DataState.Working(title, name, p) }
            }
            store.marker.writeText(GameFolder.size(store.gameDir).toString())
            importing = false
            state.value = open()
        } catch (e: Throwable) {
            importing = false
            if (before == null) store.gameDir.deleteRecursively()
            state.value = if (!cancelled) DataState.Failed(e.message ?: e.toString()) else if (before == null) DataState.Missing else runCatching { open() }.getOrElse { DataState.Failed(it.message ?: it.toString()) }
        }
    }

    private class Doc(val id: String, val path: String, val size: Long)

    private fun list(tree: Uri, id: String, prefix: String, depth: Int, out: MutableList<Doc>) {
        val columns = arrayOf(DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME, DocumentsContract.Document.COLUMN_MIME_TYPE, DocumentsContract.Document.COLUMN_SIZE)
        val folders = ArrayList<Pair<String, String>>()
        app.contentResolver.query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, id), columns, null, null, null)?.use { c ->
            while (c.moveToNext()) {
                if (cancelled) throw InterruptedException()
                val path = prefix + c.getString(1)
                if (c.getString(2) == DocumentsContract.Document.MIME_TYPE_DIR) folders += c.getString(0) to "$path/"
                else out += Doc(c.getString(0), path, c.getLong(3))
            }
        }
        if (depth > 0) folders.forEach { (child, path) -> list(tree, child, path, depth - 1, out) }
    }

    private fun copyFolder(tree: Uri, title: String) {
        val all = ArrayList<Doc>()
        list(tree, DocumentsContract.getTreeDocumentId(tree), "", 6, all)
        val prefix = GameFolder.prefixOf(all.map { it.path }) ?: throw IOException(GameFolder.notTheGame())
        val wanted = all.filter { it.path.startsWith(prefix) && GameFolder.wanted(it.path.substring(prefix.length)) }
        val files = wanted.filter { f -> File(store.gameDir, f.path.substring(prefix.length)).let { !it.isFile || it.length() != f.size } }
        val total = files.sumOf { it.size }.coerceAtLeast(1)
        val free = store.gameDir.usableSpace
        if (free < total + (64L shl 20)) throw IOException(tr("Falta espaço: são ${Format.bytes(total)} e há ${Format.bytes(free)} livres.", "Falta espacio: son ${Format.bytes(total)} y hay ${Format.bytes(free)} libres.", "Not enough space: it needs ${Format.bytes(total)} and ${Format.bytes(free)} is free."))
        val root = store.gameDir.canonicalPath + File.separator
        val buffer = ByteArray(1 shl 20)
        var done = 0L
        var shown = 0L
        for (f in files) {
            val target = File(store.gameDir, f.path.substring(prefix.length))
            if (!target.canonicalPath.startsWith(root)) throw IOException(f.path)
            target.parentFile?.mkdirs()
            val part = File(target.path + ".part")
            val input = app.contentResolver.openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, f.id)) ?: throw IOException(f.path)
            input.use { i ->
                part.outputStream().use { o ->
                    while (true) {
                        val n = i.read(buffer)
                        if (n < 0) break
                        if (cancelled) throw InterruptedException()
                        o.write(buffer, 0, n)
                        done += n
                        if (done - shown > (4L shl 20)) {
                            shown = done
                            state.value = DataState.Working(title, tr("${Format.bytes(done)} de ${Format.bytes(total)}", "${Format.bytes(done)} de ${Format.bytes(total)}", "${Format.bytes(done)} of ${Format.bytes(total)}"), done.toFloat() / total)
                        }
                    }
                }
            }
            target.delete()
            if (!part.renameTo(target)) throw IOException(f.path)
        }
        // O que sobrou de uma cópia anterior de outra pasta.
        val keep = wanted.mapTo(HashSet()) { File(store.gameDir, it.path.substring(prefix.length)).path }
        store.gameDir.walkBottomUp().filter { it.isFile && it.path !in keep }.forEach { it.delete() }
    }
}
