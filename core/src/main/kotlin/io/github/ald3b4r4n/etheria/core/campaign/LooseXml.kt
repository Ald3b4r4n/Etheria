package io.github.ald3b4r4n.etheria.core.campaign

import io.github.ald3b4r4n.etheria.core.gameText

/** Um elemento do XML da campanha; [text] já sai no idioma atual. A busca por nome desce até o fim: há marcas sem fechamento nos arquivos do jogo. */
class Node(val name: String, val attributes: Map<String, String>) {
    val children = ArrayList<Node>()
    internal val own = StringBuilder()

    val text: String get() = gameText(own.toString().replace(SPACES, " ").trim())

    fun string(key: String, default: String = "") = attributes[key.lowercase()] ?: default
    fun int(key: String, default: Int = 0) = attributes[key.lowercase()]?.trim()?.removePrefix("+")?.toIntOrNull() ?: default
    fun has(key: String) = key.lowercase() in attributes

    fun all(name: String): List<Node> = ArrayList<Node>().also { collect(name, it) }
    fun first(name: String): Node? = all(name).firstOrNull()
    fun textOf(name: String): String = first(name)?.text.orEmpty()

    private fun collect(name: String, out: MutableList<Node>) {
        for (c in children) {
            if (c.name.equals(name, ignoreCase = true)) out += c
            c.collect(name, out)
        }
    }

    private companion object {
        val SPACES = Regex("\\s+")
    }
}

/**
 * Leitor tolerante: os arquivos do jogo têm marcas sem barra, fechamentos com espaço ("</ Action >")
 * e texto fora de lugar, que um leitor de XML comum recusa.
 */
object LooseXml {
    private val ATTRIBUTE = Regex("""([\w:-]+)\s*=\s*"([^"]*)"""")
    private val ENTITY = Regex("&(#x?[0-9A-Fa-f]+|\\w+);")

    fun parse(text: String): Node {
        val root = Node("", emptyMap())
        val open = ArrayList<Node>().apply { add(root) }
        var at = 0
        while (at < text.length) {
            val start = text.indexOf('<', at)
            if (start < 0) {
                open.last().own.append(decode(text.substring(at)))
                break
            }
            open.last().own.append(decode(text.substring(at, start)))
            if (text.startsWith("<!--", start)) {
                val end = text.indexOf("-->", start)
                at = if (end < 0) text.length else end + 3
                continue
            }
            val end = text.indexOf('>', start)
            if (end < 0) break
            val tag = text.substring(start + 1, end).trim()
            at = end + 1
            when {
                tag.startsWith("?") || tag.startsWith("!") -> Unit
                tag.startsWith("/") -> {
                    val name = tag.substring(1).trim()
                    val i = open.indexOfLast { it.name.equals(name, ignoreCase = true) }
                    if (i > 0) while (open.size > i) open.removeAt(open.size - 1)
                }
                else -> {
                    val body = tag.removeSuffix("/")
                    val name = body.takeWhile { !it.isWhitespace() }
                    val node = Node(name, ATTRIBUTE.findAll(body).associate { it.groupValues[1].lowercase() to decode(it.groupValues[2]) })
                    open.last().children += node
                    if (!tag.endsWith("/")) open += node
                }
            }
        }
        return root
    }

    private fun decode(s: String): String = if ('&' !in s) s else ENTITY.replace(s) { m ->
        val e = m.groupValues[1]
        when {
            e == "apos" -> "'"
            e == "quot" -> "\""
            e == "amp" -> "&"
            e == "lt" -> "<"
            e == "gt" -> ">"
            e.startsWith("#x") -> e.substring(2).toIntOrNull(16)?.toChar()?.toString() ?: m.value
            e.startsWith("#") -> e.substring(1).toIntOrNull()?.toChar()?.toString() ?: m.value
            else -> m.value
        }
    }
}
