package com.geode.launcher

import java.io.File
import java.io.IOException
import java.io.InputStream
import java.util.UUID
import java.util.Locale

/** Source nodes may come from Android's document picker or an exported profile on disk. */
internal interface ProfileNode {
    val name: String
    val isDir: Boolean
    fun children(): List<ProfileNode>
    fun open(): InputStream
}
internal class DiskNode(private val file: File) : ProfileNode {
    override val name get() = file.name
    override val isDir get() = file.isDirectory
    override fun children(): List<ProfileNode> = (file.listFiles() ?: throw IOException("Не удалось прочитать $name"))
        .filter { it.canonicalFile == it.absoluteFile }.map(::DiskNode)
    override fun open() = file.inputStream()
}
internal data class ImportFile(val source: ProfileNode, val relative: String)
internal data class ImportPlan(val files: List<ImportFile>) {
    val hasAccount get() = files.any { it.relative == "save/CCGameManager.dat" }
    val hasLevels get() = files.any { it.relative == "save/CCLocalLevels.dat" }
    val mods get() = files.count { it.relative.startsWith("game/geode/mods/") || it.relative.endsWith(".wmod", true) }
}
internal object ProfileTransfer {
    const val loader = "venadix.winter-loader"
    private const val packs = "save/geode/mods/$loader/packs"
    private val saveNames = setOf("CCGameManager.dat", "CCLocalLevels.dat", "CCGameManager2.dat", "CCLocalLevels2.dat")
    private fun native(name: String) = name.endsWith(".geode", true) || name.endsWith(".geode.disabled", true)
    private fun safe(name: String) = name.isNotEmpty() && name != "." && name != ".." && name.length <= 240 &&
        name.none { it == '/' || it == '\\' || it.code < 32 }

    fun scan(root: ProfileNode?, documents: List<ProfileNode> = emptyList(), allowEmpty: Boolean = false): ImportPlan {
        val files = linkedMapOf<String, ImportFile>()
        var visited = 0
        fun add(node: ProfileNode, path: String) {
            require(files.put(path.lowercase(Locale.ROOT), ImportFile(node, path)) == null) { "В источнике повторяется имя файла: ${node.name}" }
        }
        fun loose(node: ProfileNode) {
            if (node.isDir || !safe(node.name)) return
            val n = node.name
            when {
                n in saveNames -> add(node,"save/$n")
                native(n) -> add(node,"game/geode/mods/$n")
                n.endsWith(".wmod",true) -> add(node,"$packs/$n")
            }
        }
        fun tree(dir: ProfileNode, prefix: String, depth: Int, metadata: Boolean = false) {
            require(depth <= 20) { "Слишком много вложенных папок" }
            for (node in dir.children()) {
                require(++visited <= 16000) { "Слишком много файлов в профиле" }
                require(safe(node.name)) { "Некорректное имя файла" }
                val path = if (prefix.isEmpty()) node.name else "$prefix/${node.name}"
                if (metadata) {
                    if (node.isDir) tree(node,path,depth+1,true) else add(node,path)
                } else if (node.isDir) {
                    when (path) {
                        "save", "game", "game/geode", "save/geode", "game/geode/mods" -> tree(node,path,depth+1)
                        "save/geode/mods", "game/geode/config", "save/geode-persistent" -> tree(node,path,depth+1,true)
                        // A selection of the game directory itself starts at geode/.
                        "geode" -> tree(node,"game/geode",depth+1)
                        "mods" -> tree(node,"game/geode/mods",depth+1)
                    }
                } else if (prefix.isEmpty() || prefix == "save" || prefix == "game/geode/mods") {
                    loose(node)
                }
            }
        }
        if (root != null) {
            val prefix = when (root.name) {
                "save" -> "save"
                "game" -> "game"
                "geode" -> "game/geode"
                "mods" -> "game/geode/mods"
                else -> ""
            }
            tree(root, prefix, 0)
        }
        documents.forEach(::loose)
        require(allowEmpty || files.isNotEmpty()) { "Нет файлов сохранения или модов. Выбери папку конкретного профиля Geode либо отдельные .dat, .geode, .wmod." }
        return ImportPlan(files.values.toList())
    }

    fun overlay(current: ImportPlan, incoming: ImportPlan): ImportPlan {
        val merged = linkedMapOf<String,ImportFile>()
        for (item in current.files + incoming.files) merged[item.relative.lowercase(Locale.ROOT)] = item
        return ImportPlan(merged.values.toList())
    }

    /** Publish only after every source closes successfully. A failed transfer cannot change the active profile. */
    fun copy(plan: ImportPlan, profiles: File, prepare: (File) -> Unit, progress: (Int) -> Unit): File {
        require(profiles.isDirectory || profiles.mkdirs()) { "Не удалось создать папку профилей" }
        val id = UUID.randomUUID().toString()
        val stage = File(profiles, ".import-$id")
        check(stage.mkdir())
        try {
            var bytes = 0L
            val buffer = ByteArray(65536)
            plan.files.forEachIndexed { index, item ->
                val out = File(stage, item.relative)
                check(out.parentFile!!.isDirectory || out.parentFile!!.mkdirs())
                var length = 0L
                item.source.open().use { input -> out.outputStream().use { output ->
                    while (true) {
                        val count = input.read(buffer)
                        if (count < 0) break
                        bytes += count
                        length += count
                        if (bytes > 8L * 1024 * 1024 * 1024) throw IOException("Размер профиля превышает 8 ГиБ")
                        output.write(buffer,0,count)
                    }
                } }
                if (length == 0L && (item.relative.removePrefix("save/") in saveNames || native(out.name) || out.name.endsWith(".wmod",true)))
                    throw IOException("Пустой файл: ${out.name}")
                progress(index+1)
            }
            prepare(stage)
            val target = File(profiles, id)
            if (!stage.renameTo(target)) throw IOException("Не удалось сохранить новый профиль")
            return target
        } finally {
            if (stage.exists()) stage.deleteRecursively()
        }
    }
}
