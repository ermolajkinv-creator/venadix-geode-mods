package com.geode.launcher

import android.net.Uri
import android.provider.DocumentsContract
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import androidx.lifecycle.viewmodel.compose.viewModel
import com.geode.launcher.main.onSettings

@Composable
internal fun WinterHome(onPlay: () -> Unit, model: WinterProfileModel = viewModel()) {
    val context = LocalContext.current
    val profile by model.profile.collectAsState()
    val preview by model.preview.collectAsState()
    val busy by model.busy.collectAsState()
    val notice by model.notice.collectAsState()
    var importing by rememberSaveable { mutableStateOf(false) }
    var profiles by rememberSaveable { mutableStateOf(false) }
    val folderPicker = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
        if(uri != null) model.pick(uri, emptyList())
    }
    val filePicker = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { files ->
        if(files.isNotEmpty()) model.pick(null,files)
    }
    BackHandler(enabled = importing || busy) { if(!busy) { model.cancel(); importing=false } }
    Surface(modifier=Modifier.fillMaxSize()) {
        Box(Modifier.fillMaxSize().safeDrawingPadding(), contentAlignment=Alignment.Center) {
            Column(
                Modifier.widthIn(max=428.dp).fillMaxWidth().verticalScroll(rememberScrollState()).padding(24.dp),
                horizontalAlignment=Alignment.CenterHorizontally, verticalArrangement=Arrangement.spacedBy(14.dp)
            ) {
                if (!importing) {
                    GeodeLogo()
                    OutlinedCard(modifier=Modifier.fillMaxWidth()) {
                        Column(Modifier.fillMaxWidth().padding(16.dp),verticalArrangement=Arrangement.spacedBy(6.dp)) {
                            Row(verticalAlignment=Alignment.CenterVertically) {
                                Text(profile?.name ?: "Профиль", Modifier.weight(1f),style=MaterialTheme.typography.titleLarge)
                                TextButton(onClick={ profiles=true }, enabled=!busy) { Text("Сменить") }
                            }
                            Text(if(profile?.account==true) "Сохранение аккаунта найдено" else "Сохранение аккаунта ещё не добавлено")
                            Text(if(profile?.levels==true) "Свои уровни перенесены" else "Файл своих уровней пока отсутствует")
                            Text("Установленных модов: ${profile?.mods ?: 0}")
                        }
                    }
                    Button(onClick=onPlay, enabled=!busy && profile!=null,modifier=Modifier.fillMaxWidth().heightIn(min=50.dp)) { Text("Играть") }
                    FilledTonalButton(onClick={ importing=true },enabled=!busy,modifier=Modifier.fillMaxWidth()) { Text("Перенести данные") }
                    Row(verticalAlignment=Alignment.CenterVertically) {
                        TextButton(onClick={ onSettings(context) },enabled=!busy) { Text("Настройки Geode") }
                        TextButton(onClick={ context.startActivity(android.content.Intent(android.content.Intent.ACTION_VIEW,Uri.parse("https://geode-sdk.org/mods"))) }) { Text("Каталог Geode") }
                    }
                } else {
                    Row(Modifier.fillMaxWidth(), verticalAlignment=Alignment.CenterVertically) {
                        IconButton(onClick={ model.cancel(); importing=false },enabled=!busy) { Icon(painterResource(R.drawable.icon_arrow_back),"Назад") }
                        Text("Перенос данных",style=MaterialTheme.typography.headlineSmall)
                    }
                    if(preview==null) {
                        Text("В системном окне выбери Geode и папку нужного профиля. Можно также выбрать отдельные файлы сохранений и модов.")
                        FilledTonalButton(onClick={
                            folderPicker.launch(DocumentsContract.buildDocumentUri("com.geode.launcher.user","root"))
                        },enabled=!busy,modifier=Modifier.fillMaxWidth()) { Text("Выбрать папку Geode") }
                        OutlinedButton(onClick={ filePicker.launch(arrayOf("*/*")) },enabled=!busy,modifier=Modifier.fillMaxWidth()) { Text("Выбрать файлы") }
                        Text("Из обычной Geometry Dash: сохрани прогресс через Account → Save, затем в игре через Winter Loader войди в аккаунт и нажми Load.",style=MaterialTheme.typography.bodyMedium)
                        if (!busy && notice.isNotBlank()) TextButton(onClick={ importing=false }) { Text("К профилю") }
                    } else {
                        val plan = preview!!
                        OutlinedCard(modifier=Modifier.fillMaxWidth()) {
                            Column(Modifier.padding(16.dp),verticalArrangement=Arrangement.spacedBy(8.dp)) {
                                Text("Выбрано файлов: ${plan.files.size}",style=MaterialTheme.typography.titleMedium)
                                Text("Аккаунт и прогресс · "+if(plan.hasAccount) "найдены" else "из текущего профиля")
                                Text("Свои уровни · "+if(plan.hasLevels) "найдены" else "из текущего профиля")
                                Text("Добавляемых файлов модов · ${plan.mods}")
                            }
                        }
                        Text("Будет создан новый профиль на основе текущего. В нём выбранные файлы заменят одноимённые. На прежний профиль можно вернуться.")
                        Button(onClick=model::importProfile,enabled=!busy,modifier=Modifier.fillMaxWidth()) { Text("Перенести в новый профиль") }
                        TextButton(onClick=model::cancel,enabled=!busy) { Text("Выбрать другое") }
                    }
                }
                if(busy) LinearProgressIndicator(modifier=Modifier.fillMaxWidth())
                if(notice.isNotEmpty()) Text(notice,style=MaterialTheme.typography.bodyMedium,color=MaterialTheme.colorScheme.onSurface)
            }
        }
    }
    if(profiles) AlertDialog(
        onDismissRequest={ profiles=false },title={Text("Профили")},
        text={ Column(Modifier.verticalScroll(rememberScrollState())) {
            val choices = listOf(null to "Основной") + model.savedProfiles.map { it.path to it.name }
            choices.forEach { (id,name) ->
                TextButton(onClick={ model.activate(id);profiles=false },enabled=!busy) { Text(if(id==model.currentId) "✓  $name" else name) }
            }
        } }, confirmButton={ TextButton(onClick={ profiles=false }) { Text("Закрыть") } }
    )
}
