package com.esp32phonelink

import android.Manifest
import android.app.NotificationChannel
import android.app.NotificationManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.core.app.NotificationCompat
import androidx.core.app.NotificationManagerCompat
import com.esp32phonelink.ui.theme.ESP32PhoneLinkTheme
import java.util.concurrent.Executors

class MainActivity : ComponentActivity() {
    companion object {
        private const val UPLOAD_CHANNEL_ID = "foto_upload_esp32"
        private const val UPLOAD_NOTIFICATION_ID = 3202
    }

    private var serviceStatus by mutableStateOf("Iniciando conexão automática...")
    private var notificationAccess by mutableStateOf(false)
    private var permissionsReady by mutableStateOf(false)
    private var esp32WifiIp by mutableStateOf("")
    private var photoToken = ""
    private var uploadStatus by mutableStateOf("Toque abaixo para escolher uma foto do celular.")
    private var uploadRunning by mutableStateOf(false)
    private var uploadProgress by mutableStateOf(0)
    private val uploadExecutor = Executors.newSingleThreadExecutor()

    private val statusReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context?, intent: Intent?) {
            serviceStatus = intent?.getStringExtra(AutoLinkService.EXTRA_STATUS) ?: serviceStatus
            if (intent?.hasExtra(AutoLinkService.EXTRA_WIFI_IP) == true) {
                val receivedIp = intent.getStringExtra(AutoLinkService.EXTRA_WIFI_IP).orEmpty()
                if (receivedIp.isNotBlank()) esp32WifiIp = receivedIp
            }

            val error = intent?.getStringExtra(AutoLinkService.EXTRA_PHOTO_ERROR).orEmpty()
            if (error.isNotBlank()) {
                uploadRunning = false
                uploadStatus = "Não foi possível preparar o Arepo: $error"
            }

            val token = intent?.getStringExtra(AutoLinkService.EXTRA_PHOTO_TOKEN).orEmpty()
            if (token.isNotBlank()) {
                photoToken = token
                uploadRunning = false
                uploadStatus = "Arepo pronto. Escolha a foto."
                photoPicker.launch("image/*")
            }
        }
    }

    private val permissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) {
        permissionsReady = hasBluetoothPermissions()
        if (permissionsReady) startAutomaticService()
    }

    private val photoPicker = registerForActivityResult(
        ActivityResultContracts.GetContent()
    ) { uri ->
        if (uri != null) {
            uploadSelectedPhoto(uri)
        } else {
            uploadRunning = false
            uploadStatus = "Seleção de foto cancelada"
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        permissionsReady = hasBluetoothPermissions()
        notificationAccess = PhoneNotificationListener.isNotificationAccessEnabled(this)
        registerStatusReceiver()
        createUploadNotificationChannel()
        if (permissionsReady) {
            startAutomaticService()
            requestNotificationPermissionIfNeeded()
        } else {
            requestRequiredPermissions()
        }

        setContent {
            ESP32PhoneLinkTheme {
                AutomaticHome(
                    status = serviceStatus,
                    permissionsReady = permissionsReady,
                    notificationAccess = notificationAccess,
                    wifiIp = esp32WifiIp,
                    uploadStatus = uploadStatus,
                    uploadRunning = uploadRunning,
                    uploadProgress = uploadProgress,
                    onPermissions = ::requestRequiredPermissions,
                    onNotificationAccess = {
                        startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS))
                    },
                    onReactivate = ::startAutomaticService,
                    onSelectPhoto = ::requestPhotoSession
                )
            }
        }
    }

    override fun onResume() {
        super.onResume()
        notificationAccess = PhoneNotificationListener.isNotificationAccessEnabled(this)
        permissionsReady = hasBluetoothPermissions()
        if (permissionsReady) startAutomaticService()
    }

    override fun onDestroy() {
        try {
            unregisterReceiver(statusReceiver)
        } catch (_: Exception) {
        }
        uploadExecutor.shutdownNow()
        super.onDestroy()
    }

    private fun requestPhotoSession() {
        if (uploadRunning) return

        uploadRunning = true
        uploadProgress = 0
        uploadStatus = "Preparando o Arepo para receber..."

        val intent = Intent(this, AutoLinkService::class.java)
            .setAction(AutoLinkService.ACTION_PREPARE_PHOTO)

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            startForegroundService(intent)
        } else {
            startService(intent)
        }
    }

    private fun uploadSelectedPhoto(uri: Uri) {
        if (uploadRunning) return
        val targetIp = esp32WifiIp
        val accessToken = photoToken
        uploadRunning = true
        uploadProgress = 0
        uploadStatus = "Enviando foto para o Arepo..."
        showUploadNotification(0)
        uploadExecutor.execute {
            val result = PhotoUploader.upload(
                applicationContext,
                uri,
                targetIp,
                accessToken
            ) { progress ->
                runOnUiThread {
                    uploadProgress = progress
                    uploadStatus = "Enviando foto para o Arepo... $progress%"
                    showUploadNotification(progress)
                }
            }
            runOnUiThread {
                uploadRunning = false
                uploadProgress = if (result.success) 100 else uploadProgress
                uploadStatus = result.message
                showUploadNotification(
                    uploadProgress,
                    finished = true,
                    success = result.success
                )
            }
        }
    }

    private fun createUploadNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val channel = NotificationChannel(
                UPLOAD_CHANNEL_ID,
                "Envio de fotos ao ESP32",
                NotificationManager.IMPORTANCE_LOW
            ).apply {
                description = "Mostra a porcentagem do envio de fotos ao Arepo OS"
                setSound(null, null)
            }
            getSystemService(NotificationManager::class.java)
                .createNotificationChannel(channel)
        }
    }

    private fun showUploadNotification(
        progress: Int,
        finished: Boolean = false,
        success: Boolean = false
    ) {
        if (
            Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) !=
                PackageManager.PERMISSION_GRANTED
        ) return

        val title = when {
            !finished -> "Enviando foto ao ESP32"
            success -> "Foto enviada ao ESP32"
            else -> "Falha ao enviar foto"
        }
        val text = when {
            !finished && progress == 0 -> "Preparando imagem..."
            !finished -> "$progress% enviado"
            success -> "100% — salva no cartão SD"
            else -> "Envio interrompido em $progress%"
        }
        val builder = NotificationCompat.Builder(this, UPLOAD_CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_upload)
            .setContentTitle(title)
            .setContentText(text)
            .setOnlyAlertOnce(true)
            .setOngoing(!finished)
            .setAutoCancel(finished)
            .setPriority(NotificationCompat.PRIORITY_LOW)

        if (!finished) builder.setProgress(100, progress, progress == 0)

        NotificationManagerCompat.from(this)
            .notify(UPLOAD_NOTIFICATION_ID, builder.build())
    }

    private fun requestNotificationPermissionIfNeeded() {
        if (
            Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) !=
                PackageManager.PERMISSION_GRANTED
        ) {
            permissionLauncher.launch(arrayOf(Manifest.permission.POST_NOTIFICATIONS))
        }
    }

    private fun registerStatusReceiver() {
        val filter = IntentFilter(AutoLinkService.ACTION_STATUS)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            registerReceiver(statusReceiver, filter, Context.RECEIVER_NOT_EXPORTED)
        } else {
            @Suppress("DEPRECATION")
            registerReceiver(statusReceiver, filter)
        }
    }

    private fun startAutomaticService() {
        val intent = Intent(this, AutoLinkService::class.java)
            .setAction(AutoLinkService.ACTION_REQUEST_STATE)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            startForegroundService(intent)
        } else {
            startService(intent)
        }
        serviceStatus = "Modo automático ativo"
    }

    private fun hasBluetoothPermissions(): Boolean {
        return if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) == PackageManager.PERMISSION_GRANTED &&
                checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED
        } else {
            checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED
        }
    }

    private fun requestRequiredPermissions() {
        val permissions = mutableListOf<String>()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            permissions += Manifest.permission.BLUETOOTH_SCAN
            permissions += Manifest.permission.BLUETOOTH_CONNECT
        } else {
            permissions += Manifest.permission.ACCESS_FINE_LOCATION
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            permissions += Manifest.permission.POST_NOTIFICATIONS
        }
        permissionLauncher.launch(permissions.toTypedArray())
    }
}

@Composable
private fun AutomaticHome(
    status: String,
    permissionsReady: Boolean,
    notificationAccess: Boolean,
    wifiIp: String,
    uploadStatus: String,
    uploadRunning: Boolean,
    uploadProgress: Int,
    onPermissions: () -> Unit,
    onNotificationAccess: () -> Unit,
    onReactivate: () -> Unit,
    onSelectPhoto: () -> Unit
) {
    Box(modifier = Modifier.fillMaxSize()) {
      Surface(
        modifier = Modifier.fillMaxSize(),
        color = MaterialTheme.colorScheme.background,
        contentColor = MaterialTheme.colorScheme.onBackground
    ) {
        Column(
            modifier = Modifier.fillMaxSize().safeDrawingPadding()
                .verticalScroll(rememberScrollState()).padding(20.dp),
            verticalArrangement = Arrangement.Center
        ) {
            Text("ESP32 GO", style = MaterialTheme.typography.headlineLarge)
            Text(
                "Conexão automática com o Arepo OS",
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
            Spacer(Modifier.height(22.dp))
            Card(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(18.dp)) {
                    Text("FUNCIONAMENTO AUTOMÁTICO", style = MaterialTheme.typography.labelLarge)
                    Spacer(Modifier.height(8.dp))
                    Text(status, style = MaterialTheme.typography.titleLarge)
                    Spacer(Modifier.height(8.dp))
                    Text("Você pode fechar esta tela. Música, capa e comandos continuam funcionando em segundo plano.")
                }
            }
            Spacer(Modifier.height(14.dp))
            Card(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(18.dp)) {
                    Text("ENVIAR FOTO AO CARTÃO SD", style = MaterialTheme.typography.labelLarge)
                    Spacer(Modifier.height(8.dp))
                    Text(
                        if (wifiIp.isBlank()) "IP: aguardando Arepo no Wi-Fi" else "IP: $wifiIp",
                        color = if (wifiIp.isBlank()) MaterialTheme.colorScheme.error
                        else MaterialTheme.colorScheme.primary
                    )
                    Spacer(Modifier.height(8.dp))
                    Button(
                        onClick = onSelectPhoto,
                        enabled = !uploadRunning,
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Text(if (uploadRunning) "PREPARANDO / ENVIANDO..." else "ENVIAR FOTO DO CELULAR")
                    }
                    Spacer(Modifier.height(8.dp))
                    if (uploadRunning || uploadProgress > 0) {
                        LinearProgressIndicator(
                            progress = { uploadProgress / 100f },
                            modifier = Modifier.fillMaxWidth()
                        )
                        Spacer(Modifier.height(6.dp))
                        Text(
                            "$uploadProgress%",
                            style = MaterialTheme.typography.labelMedium,
                            color = MaterialTheme.colorScheme.primary
                        )
                        Spacer(Modifier.height(8.dp))
                    }
                    Text(uploadStatus, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    Spacer(Modifier.height(6.dp))
                    Text(
                        "A foto preenche 480×320, é recortada ao centro e enviada rapidamente para /MiniOS/images.",
                        style = MaterialTheme.typography.bodySmall
                    )
                }
            }
            if (!permissionsReady) {
                Spacer(Modifier.height(14.dp))
                Button(onClick = onPermissions, modifier = Modifier.fillMaxWidth()) {
                    Text("AUTORIZAR BLUETOOTH")
                }
            }
            if (!notificationAccess) {
                Spacer(Modifier.height(10.dp))
                Button(onClick = onNotificationAccess, modifier = Modifier.fillMaxWidth()) {
                    Text("AUTORIZAR MÚSICA E AVISOS")
                }
            }
            Spacer(Modifier.height(10.dp))
            Button(onClick = onReactivate, modifier = Modifier.fillMaxWidth()) {
                Text("REATIVAR CONEXÃO")
            }
        }
    }

      if (uploadRunning) {
        Surface(
            modifier = Modifier.fillMaxSize(),
            color = MaterialTheme.colorScheme.scrim.copy(alpha = 0.92f),
            contentColor = MaterialTheme.colorScheme.onPrimary
        ) {
            Column(
                modifier = Modifier.fillMaxSize().padding(36.dp),
                verticalArrangement = Arrangement.Center,
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                Text(
                    if (uploadProgress == 0) "PREPARANDO FOTO" else "ENVIANDO AO ESP32",
                    style = MaterialTheme.typography.titleLarge
                )
                Spacer(Modifier.height(24.dp))
                if (uploadProgress == 0) {
                    LinearProgressIndicator(modifier = Modifier.fillMaxWidth())
                } else {
                    LinearProgressIndicator(
                        progress = { uploadProgress / 100f },
                        modifier = Modifier.fillMaxWidth()
                    )
                }
                Spacer(Modifier.height(18.dp))
                Text("$uploadProgress%", style = MaterialTheme.typography.headlineLarge)
                Spacer(Modifier.height(8.dp))
                Text("Aguarde até a confirmação do cartão SD")
            }
        }
      }
}}
