package com.geode.launcher

import android.app.Application
import android.content.ContentResolver
import android.net.Uri
import android.provider.DocumentsContract
import android.provider.DocumentsContract.Document
import android.provider.OpenableColumns
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.geode.launcher.utils.LaunchUtils
import com.geode.launcher.utils.Profile
import com.geode.launcher.utils.ProfileManager
import java.io.File
import java.io.IOException
import java.text.DateFormat
import java.util.Date
import java.util.zip.ZipFile
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

private class PickedNode(
    private val resolver: ContentResolver, private val uri: Uri,
    override val name: String, override val isDir: Boolean, private val tree: Uri? = null
) : ProfileNode {
    override fun open() = resolver.openInputStream(uri) ?: throw IOException("Не удалось открыть $name")
    override fun children(): List<ProfileNode> {
        val root = requireNotNull(tree)
        val parent = DocumentsContract.buildChildDocumentsUriUsingTree(root, DocumentsContract.getDocumentId(uri))
        return resolver.query(parent, arrayOf(Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE),null,null,null)?.use { c ->
            buildList {
                while(c.moveToNext()) {
                    require(size < 16000) { "В папке слишком много файлов" }
                    val child = DocumentsContract.buildDocumentUriUsingTree(root,c.getString(0))
                    add(PickedNode(resolver,child,c.getString(1),c.getString(2)==Document.MIME_TYPE_DIR,root))
                }
            }
        } ?: throw IOException("Нет доступа к папке $name")
    }
    companion object {
        fun from(resolver: ContentResolver, uri: Uri, directory: Boolean): ProfileNode {
            val doc = if (directory) DocumentsContract.buildDocumentUriUsingTree(uri,DocumentsContract.getTreeDocumentId(uri)) else uri
            val name = resolver.query(doc,arrayOf(OpenableColumns.DISPLAY_NAME),null,null,null)?.use { if(it.moveToFirst()) it.getString(0) else null }
                ?: throw IOException("Не удалось прочитать имя файла")
            return PickedNode(resolver,doc,name,directory,if(directory) uri else null)
        }
    }
}

internal data class ProfileSummary(val name: String, val account: Boolean, val levels: Boolean, val mods: Int)
internal class WinterProfileModel(private val app: Application): AndroidViewModel(app) {
    private val manager = ProfileManager.get(app)
    val profile = MutableStateFlow<ProfileSummary?>(null)
    val savedProfiles get() = manager.getProfiles()
    val currentId get() = manager.getCurrentProfile()
    val busy = MutableStateFlow(false)
    val notice = MutableStateFlow("")
    private val pending = MutableStateFlow<ImportPlan?>(null)
    val preview = pending.asStateFlow()
    init { refresh() }

    // Install our embedded Geode extension once per profile, preserving renamed, disabled and updated copies.
    private fun seed(dir: File) {
        val marker = File(dir, ".winter-loader-initialized")
        if (marker.exists()) return
        val mods = File(dir,"game/geode/mods")
        check(mods.isDirectory || mods.mkdirs())
        val exists = (mods.listFiles() ?: throw IOException("Нет доступа к модам")).any { file ->
            if (!file.name.endsWith(".geode",true) && !file.name.endsWith(".geode.disabled",true)) false
            else runCatching { ZipFile(file).use { z ->
                val manifest = z.getEntry("mod.json") ?: return@use false
                if (manifest.size !in 1..131072) return@use false
                z.getInputStream(manifest).bufferedReader().use { JSONObject(it.readText()).optString("id") == ProfileTransfer.loader }
            } }.getOrDefault(false)
        }
        if (!exists) {
            val target = File(mods,"${ProfileTransfer.loader}.geode")
            check(!target.exists()) { "В папке mods конфликт имён с Winter Loader" }
            val temp = File.createTempFile("winter-loader-", ".part",mods)
            try {
                app.assets.open(target.name).use { input -> temp.outputStream().use { input.copyTo(it) } }
                check(temp.renameTo(target)) { "Не удалось установить встроенную библиотеку модов" }
            } finally { temp.delete() }
        }
        marker.createNewFile()
    }
    private fun summary(): ProfileSummary {
        val base = LaunchUtils.getBaseDirectory(app)
        seed(base)
        val name = currentId?.let { manager.getProfile(it)?.name } ?: "Основной"
        return ProfileSummary(name,File(base,"save/CCGameManager.dat").isFile, File(base,"save/CCLocalLevels.dat").isFile,
            File(base,"game/geode/mods").listFiles()?.count { it.name.endsWith(".geode",true) || it.name.endsWith(".geode.disabled",true) } ?: 0)
    }
    private fun job(block: suspend () -> Unit) {
        if (busy.value) return
        busy.value = true; notice.value = ""
        viewModelScope.launch {
            try { withContext(Dispatchers.IO) { block() } }
            catch(e: Exception) { notice.value = e.localizedMessage ?: "Не удалось прочитать данные" }
            finally { busy.value = false }
        }
    }
    fun refresh() = job { profile.value = summary() }
    fun pick(folder: Uri?, files: List<Uri>) = job {
        pending.value = null
        pending.value = ProfileTransfer.scan(folder?.let { PickedNode.from(app.contentResolver,it,true) },
            files.map { PickedNode.from(app.contentResolver,it,false) })
    }
    fun cancel() { if (!busy.value) pending.value = null }
    fun activate(id: String?) = job {
        val old = currentId
        try {
            manager.setCurrentProfile(id)
            profile.value = summary()
        } catch(e: Exception) { manager.setCurrentProfile(old); throw e }
    }
    fun importProfile() {
        val plan = pending.value ?: return
        job {
            val base = LaunchUtils.getBaseDirectory(app,true)
            val active = ProfileTransfer.scan(DiskNode(LaunchUtils.getBaseDirectory(app)),allowEmpty = true)
            val combined = ProfileTransfer.overlay(active,plan)
            val dir = ProfileTransfer.copy(combined, File(base,"profiles"),::seed) { done ->
                notice.value = "Копирование · $done из ${combined.files.size}"
            }
            val stamp = DateFormat.getDateTimeInstance(DateFormat.SHORT,DateFormat.SHORT).format(Date())
            val label = "Перенос $stamp"
            manager.storeProfile(Profile(dir.name,label))
            manager.setCurrentProfile(dir.name)
            pending.value = null
            profile.value = summary()
            notice.value = "Профиль перенесён и выбран для игры."
        }
    }
}
