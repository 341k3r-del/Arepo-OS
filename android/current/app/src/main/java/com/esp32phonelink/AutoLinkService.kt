package com.esp32phonelink

import android.Manifest
import android.annotation.SuppressLint
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.os.BatteryManager
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.util.Log
import androidx.core.app.NotificationCompat
import java.io.ByteArrayOutputStream
import java.io.DataOutputStream
import java.net.HttpURLConnection
import java.net.URL
import java.text.SimpleDateFormat
import java.util.ArrayDeque
import java.util.Date
import java.util.Locale
import java.util.UUID
import java.util.concurrent.Executors

class AutoLinkService : Service() {

    companion object {
        const val ACTION_STATUS = "com.esp32phonelink.AUTO_STATUS"
        const val ACTION_REQUEST_STATE = "com.esp32phonelink.REQUEST_STATE"
        const val ACTION_PREPARE_PHOTO = "com.esp32phonelink.PREPARE_PHOTO"
        const val ACTION_WIFI_SCAN = "com.esp32phonelink.WIFI_SCAN"
        const val ACTION_WIFI_CONNECT = "com.esp32phonelink.WIFI_CONNECT"
        const val ACTION_WIFI_STATUS = "com.esp32phonelink.WIFI_STATUS"
        const val ACTION_WIFI_FORGET = "com.esp32phonelink.WIFI_FORGET"
        const val EXTRA_STATUS = "status"
        const val EXTRA_WIFI_IP = "wifi_ip"
        const val EXTRA_WIFI_STATE = "wifi_state"
        const val EXTRA_WIFI_SSID = "wifi_ssid"
        const val EXTRA_WIFI_SCAN_STATUS = "wifi_scan_status"
        const val EXTRA_WIFI_NETWORKS = "wifi_networks"
        const val EXTRA_WIFI_PASSWORD = "wifi_password"
        const val EXTRA_PHOTO_TOKEN = "photo_token"
        const val EXTRA_PHOTO_ERROR = "photo_error"

        private const val DEVICE_NAME = "ESP32-PHONE-LINK"
        private const val CHANNEL_ID = "esp32_go_automatico"
        private const val NOTIFICATION_ID = 3201
        private const val SCAN_TIMEOUT_MS = 12_000L
        private const val CONNECTION_TIMEOUT_MS = 20_000L
        private const val RECONNECT_DELAY_MS = 3_000L
        private const val COVER_SIZE_PX = 112
        private const val COVER_SERVER_PORT = 81
        private const val TAG = "ESP32_GO_AUTO"

        private val SERVICE_UUID = UUID.fromString("6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
        private val RX_UUID = UUID.fromString("6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
        private val TX_UUID = UUID.fromString("6E400003-B5A3-F393-E0A9-E50E24DCCA9E")
        private val CCCD_UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
    }

    private val handler = Handler(Looper.getMainLooper())
    private val artworkExecutor = Executors.newSingleThreadExecutor()
    private lateinit var bluetoothManager: BluetoothManager
    private lateinit var mediaController: PhoneMediaController

    private var bluetoothGatt: BluetoothGatt? = null
    private var rxCharacteristic: BluetoothGattCharacteristic? = null
    private var txCharacteristic: BluetoothGattCharacteristic? = null
    private var isScanning = false
    private var isConnecting = false
    private var isConnected = false
    private var gattReady = false
    private var txBusy = false
    private val txQueue = ArrayDeque<String>()

    private var esp32WifiIp = ""
    private var esp32WifiState = "Aguardando status do Arepo"
    private var esp32WifiSsid = ""
    private var wifiScanStatus = "Toque em BUSCAR REDES"
    private val wifiScanResults = ArrayList<String>()
    private var lastArtworkScheduledKey = ""
    private var lastArtworkUploadedKey = ""
    private var artworkUploadRunning = false
    private var artworkRetryAfterMs = 0L
    private var periodicTicks = 0

    private val reconnectRunnable = Runnable { startConnection() }
    private val connectionTimeoutRunnable = Runnable {
        if (!gattReady) {
            Log.w(TAG, "Tempo limite da conexao BLE; reiniciando tentativa")
            publishStatus("Reconectando automaticamente...")
            closeGatt()
            scheduleReconnect()
        }
    }

    private val periodicRunnable = object : Runnable {
        override fun run() {
            if (gattReady && isConnected) {
                sendMediaState(includeVolume = periodicTicks % 5 == 0)
                scheduleArtworkUploadIfNeeded()
                if (esp32WifiIp.isBlank() && periodicTicks % 8 == 0) {
                    queueMessage("WIFISTATUS")
                }
                if (periodicTicks % 30 == 0) {
                    syncTime()
                    sendBattery()
                }
                periodicTicks++
            }
            handler.postDelayed(this, 1_000L)
        }
    }

    override fun onCreate() {
        super.onCreate()
        bluetoothManager = getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
        mediaController = PhoneMediaController(applicationContext)
        createNotificationChannel()
        startForegroundCompat(buildNotification("Iniciando conexão automática"))
        installNotificationBridge()
        handler.post(periodicRunnable)
        startConnection()
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_REQUEST_STATE -> broadcastState()
            ACTION_PREPARE_PHOTO -> {
                if (gattReady && isConnected) {
                    queueMessage("PHOTORECEIVE")
                } else {
                    broadcastPhotoSession(error = "Bluetooth do Arepo ainda não conectado")
                }
            }
            ACTION_WIFI_SCAN -> runWifiCommand("Buscando redes...") {
                wifiScanResults.clear()
                wifiScanStatus = "Buscando redes no Arepo..."
                queueMessage("WIFISCAN")
            }
            ACTION_WIFI_CONNECT -> {
                val ssid = intent.getStringExtra(EXTRA_WIFI_SSID).orEmpty().trim()
                val password = intent.getStringExtra(EXTRA_WIFI_PASSWORD).orEmpty()
                when {
                    ssid.isBlank() -> {
                        esp32WifiState = "Selecione ou digite uma rede"
                        broadcastState()
                    }
                    ssid.contains('|') || password.contains('|') -> {
                        esp32WifiState = "SSID ou senha contém caractere não suportado: |"
                        broadcastState()
                    }
                    else -> runWifiCommand("Conectando a $ssid...") {
                        esp32WifiState = "Conectando..."
                        esp32WifiSsid = ssid
                        esp32WifiIp = ""
                        queueMessage("WIFISET|$ssid|$password")
                    }
                }
            }
            ACTION_WIFI_STATUS -> runWifiCommand("Consultando Wi-Fi...") {
                queueMessage("WIFISTATUS")
            }
            ACTION_WIFI_FORGET -> runWifiCommand("Esquecendo rede salva...") {
                queueMessage("WIFIFORGET")
            }
        }
        if (!gattReady && !isScanning && !isConnecting) startConnection()
        return START_STICKY
    }

    private inline fun runWifiCommand(pendingStatus: String, command: () -> Unit) {
        if (!gattReady || !isConnected) {
            esp32WifiState = "Bluetooth do Arepo ainda não conectado"
            broadcastState()
            return
        }
        esp32WifiState = pendingStatus
        command()
        broadcastState()
    }

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onDestroy() {
        handler.removeCallbacksAndMessages(null)
        PhoneNotificationListener.notificationCallback = null
        closeGatt()
        artworkExecutor.shutdownNow()
        super.onDestroy()
    }

    override fun onTaskRemoved(rootIntent: Intent?) {
        handler.postDelayed(reconnectRunnable, RECONNECT_DELAY_MS)
        super.onTaskRemoved(rootIntent)
    }

    private fun createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val channel = NotificationChannel(
                CHANNEL_ID,
                "Conexão automática ESP32 GO",
                NotificationManager.IMPORTANCE_LOW
            ).apply {
                description = "Mantém música, capa e comandos conectados ao MiniOS"
                setShowBadge(false)
            }
            getSystemService(NotificationManager::class.java).createNotificationChannel(channel)
        }
    }

    private fun buildNotification(status: String): Notification {
        val openIntent = Intent(this, MainActivity::class.java)
        val pending = PendingIntent.getActivity(
            this,
            0,
            openIntent,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )
        return NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
            .setContentTitle("ESP32 GO")
            .setContentText(status)
            .setContentIntent(pending)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .setCategory(NotificationCompat.CATEGORY_SERVICE)
            .build()
    }

    private fun startForegroundCompat(notification: Notification) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(
                NOTIFICATION_ID,
                notification,
                ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE
            )
        } else {
            startForeground(NOTIFICATION_ID, notification)
        }
    }

    private fun withWifiState(intent: Intent): Intent = intent
        .putExtra(EXTRA_WIFI_IP, esp32WifiIp)
        .putExtra(EXTRA_WIFI_STATE, esp32WifiState)
        .putExtra(EXTRA_WIFI_SSID, esp32WifiSsid)
        .putExtra(EXTRA_WIFI_SCAN_STATUS, wifiScanStatus)
        .putStringArrayListExtra(EXTRA_WIFI_NETWORKS, ArrayList(wifiScanResults))

    private fun publishStatus(status: String) {
        Log.i(TAG, status)
        val intent = withWifiState(Intent(ACTION_STATUS))
            .setPackage(packageName)
            .putExtra(EXTRA_STATUS, status)
        sendBroadcast(intent)
        getSystemService(NotificationManager::class.java)
            .notify(NOTIFICATION_ID, buildNotification(status))
    }

    private fun broadcastState() {
        sendBroadcast(
            withWifiState(Intent(ACTION_STATUS))
                .setPackage(packageName)
        )
    }

    private fun broadcastPhotoSession(
        ip: String = "",
        token: String = "",
        error: String = ""
    ) {
        sendBroadcast(
            withWifiState(Intent(ACTION_STATUS))
                .setPackage(packageName)
                .putExtra(EXTRA_WIFI_IP, if (ip.isNotBlank()) ip else esp32WifiIp)
                .putExtra(EXTRA_PHOTO_TOKEN, token)
                .putExtra(EXTRA_PHOTO_ERROR, error)
        )
    }

    private fun hasBluetoothPermissions(): Boolean {
        return if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) == PackageManager.PERMISSION_GRANTED &&
                checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED
        } else {
            checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED
        }
    }

    private fun startConnection() {
        handler.removeCallbacks(reconnectRunnable)
        if (gattReady || isConnected || isScanning || isConnecting) return
        if (!hasBluetoothPermissions()) {
            publishStatus("Abra o app uma vez para autorizar o Bluetooth")
            return
        }
        val adapter = bluetoothManager.adapter
        if (adapter == null || !adapter.isEnabled) {
            publishStatus("Aguardando o Bluetooth ser ligado")
            scheduleReconnect()
            return
        }

        // O perfil HID do MiniOS pode se conectar antes do app e interromper
        // o anuncio. Como o aparelho ja esta pareado, conectamos diretamente
        // ao dispositivo conhecido sem depender de uma nova busca BLE.
        val knownDevice = try {
            adapter.bondedDevices.firstOrNull { device ->
                device.name == DEVICE_NAME
            }
        } catch (_: SecurityException) {
            null
        }

        if (knownDevice != null) {
            connectDevice(knownDevice)
            return
        }

        startScan()
    }

    @SuppressLint("MissingPermission")
    private fun startScan() {
        val scanner = bluetoothManager.adapter?.bluetoothLeScanner
        if (scanner == null) {
            scheduleReconnect()
            return
        }
        isScanning = true
        publishStatus("Procurando o MiniOS...")
        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()
        scanner.startScan(null, settings, scanCallback)
        handler.postDelayed({
            if (isScanning) {
                try { scanner.stopScan(scanCallback) } catch (_: Exception) {}
                isScanning = false
                publishStatus("MiniOS não encontrado; tentando novamente")
                scheduleReconnect()
            }
        }, SCAN_TIMEOUT_MS)
    }

    private val scanCallback = object : ScanCallback() {
        @SuppressLint("MissingPermission")
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val name = result.scanRecord?.deviceName ?: try {
                result.device.name
            } catch (_: SecurityException) {
                null
            }
            if (name != DEVICE_NAME) return
            try { bluetoothManager.adapter?.bluetoothLeScanner?.stopScan(this) } catch (_: Exception) {}
            isScanning = false
            connectDevice(result.device)
        }

        override fun onScanFailed(errorCode: Int) {
            isScanning = false
            publishStatus("Reconectando automaticamente...")
            scheduleReconnect()
        }
    }

    @SuppressLint("MissingPermission")
    private fun connectDevice(device: BluetoothDevice) {
        publishStatus("Conectando ao MiniOS...")
        closeGatt()
        isConnecting = true
        bluetoothGatt = device.connectGatt(this, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
        if (bluetoothGatt == null) {
            isConnecting = false
            publishStatus("Reconectando automaticamente...")
            scheduleReconnect()
            return
        }
        handler.removeCallbacks(connectionTimeoutRunnable)
        handler.postDelayed(connectionTimeoutRunnable, CONNECTION_TIMEOUT_MS)
    }

    private val gattCallback = object : BluetoothGattCallback() {
        @SuppressLint("MissingPermission")
        override fun onConnectionStateChange(gatt: BluetoothGatt, status: Int, newState: Int) {
            if (bluetoothGatt !== gatt) {
                try { gatt.close() } catch (_: Exception) {}
                return
            }
            if (newState == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                bluetoothGatt = gatt
                isConnecting = false
                isConnected = true
                publishStatus("Preparando conexão...")
                if (!gatt.requestMtu(247)) gatt.discoverServices()
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED || status != BluetoothGatt.GATT_SUCCESS) {
                failGattAndReconnect(gatt, "BLE desconectado, status=$status")
            }
        }

        @SuppressLint("MissingPermission")
        override fun onMtuChanged(gatt: BluetoothGatt, mtu: Int, status: Int) {
            gatt.discoverServices()
        }

        override fun onServicesDiscovered(gatt: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                failGattAndReconnect(gatt, "Falha ao descobrir servicos, status=$status")
                return
            }
            val service = gatt.getService(SERVICE_UUID)
            rxCharacteristic = service?.getCharacteristic(RX_UUID)
            txCharacteristic = service?.getCharacteristic(TX_UUID)
            if (rxCharacteristic == null || txCharacteristic == null) {
                publishStatus("Serviço do MiniOS não encontrado")
                failGattAndReconnect(gatt, "Caracteristicas UART BLE ausentes")
                return
            }
            enableNotifications(gatt)
        }

        override fun onDescriptorWrite(gatt: BluetoothGatt, descriptor: BluetoothGattDescriptor, status: Int) {
            if (descriptor.uuid == CCCD_UUID && status == BluetoothGatt.GATT_SUCCESS) {
                handler.removeCallbacks(connectionTimeoutRunnable)
                gattReady = true
                publishStatus("Conectado automaticamente")
                syncAllPhoneData()
            } else if (descriptor.uuid == CCCD_UUID) {
                failGattAndReconnect(gatt, "Falha ao ativar notificacoes, status=$status")
            }
        }

        override fun onCharacteristicWrite(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            status: Int
        ) {
            if (characteristic.uuid == RX_UUID) {
                handler.postDelayed({
                    txBusy = false
                    sendNextQueuedMessage()
                }, 75L)
            }
        }

        @Deprecated("Deprecated in API 33")
        override fun onCharacteristicChanged(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
                receiveBleNotification(characteristic.value)
            }
        }

        override fun onCharacteristicChanged(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray
        ) {
            receiveBleNotification(value)
        }
    }

    @SuppressLint("MissingPermission")
    private fun enableNotifications(gatt: BluetoothGatt) {
        val characteristic = txCharacteristic ?: return
        if (!gatt.setCharacteristicNotification(characteristic, true)) {
            failGattAndReconnect(gatt, "Falha ao preparar notificacoes")
            return
        }
        val descriptor = characteristic.getDescriptor(CCCD_UUID) ?: run {
            failGattAndReconnect(gatt, "Descritor de notificacao ausente")
            return
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            gatt.writeDescriptor(descriptor, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
        } else {
            @Suppress("DEPRECATION")
            descriptor.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
            @Suppress("DEPRECATION")
            gatt.writeDescriptor(descriptor)
        }
    }

    private fun scheduleReconnect() {
        handler.removeCallbacks(reconnectRunnable)
        handler.postDelayed(reconnectRunnable, RECONNECT_DELAY_MS)
    }

    private fun failGattAndReconnect(gatt: BluetoothGatt, reason: String) {
        if (bluetoothGatt !== gatt) {
            try { gatt.close() } catch (_: Exception) {}
            return
        }
        Log.w(TAG, reason)
        publishStatus("Reconectando automaticamente...")
        closeGatt()
        scheduleReconnect()
    }

    @SuppressLint("MissingPermission")
    private fun closeGatt() {
        handler.removeCallbacks(connectionTimeoutRunnable)
        try {
            bluetoothGatt?.disconnect()
            bluetoothGatt?.close()
        } catch (_: Exception) {
        }
        bluetoothGatt = null
        rxCharacteristic = null
        txCharacteristic = null
        isConnected = false
        isConnecting = false
        gattReady = false
        txBusy = false
        synchronized(txQueue) { txQueue.clear() }
    }

    private fun queueMessage(message: String) {
        if (!gattReady || !isConnected) return
        synchronized(txQueue) { txQueue.addLast(message) }
        handler.post { sendNextQueuedMessage() }
    }

    private fun sendNextQueuedMessage() {
        if (txBusy || !gattReady || !isConnected) return
        val message = synchronized(txQueue) {
            if (txQueue.isEmpty()) null else txQueue.removeFirst()
        } ?: return
        txBusy = true
        sendMessageInternal(message)
    }

    @SuppressLint("MissingPermission")
    private fun sendMessageInternal(message: String) {
        val gatt = bluetoothGatt
        val characteristic = rxCharacteristic
        if (gatt == null || characteristic == null) {
            txBusy = false
            return
        }
        val data = message.toByteArray(Charsets.UTF_8)
        val started = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            gatt.writeCharacteristic(
                characteristic,
                data,
                BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
            ) == BluetoothGatt.GATT_SUCCESS
        } else {
            @Suppress("DEPRECATION")
            characteristic.writeType = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
            @Suppress("DEPRECATION")
            characteristic.value = data
            @Suppress("DEPRECATION")
            gatt.writeCharacteristic(characteristic)
        }
        if (!started) {
            txBusy = false
            handler.postDelayed(::sendNextQueuedMessage, 150L)
        }
    }

    private fun receiveBleNotification(data: ByteArray) {
        val raw = data.toString(Charsets.UTF_8).trim()
        if (raw.isBlank()) return
        raw.lines().forEach { message ->
            when {
                message.startsWith("WIFISCAN_BEGIN|") -> {
                    wifiScanResults.clear()
                    val expected = message.split("|").getOrNull(1).orEmpty()
                    wifiScanStatus = "Recebendo redes: $expected encontradas"
                    broadcastState()
                }
                message.startsWith("WIFIAP|") -> {
                    // R5.11 wire format: WIFIAP|SSID|RSSI|CHANNEL|SECURITY.
                    val parts = message.split("|", limit = 5)
                    val ssid = parts.getOrNull(1).orEmpty()
                    val rssi = parts.getOrNull(2).orEmpty()
                    val channel = parts.getOrNull(3).orEmpty()
                    val security = parts.getOrNull(4).orEmpty()
                    if (ssid.isNotBlank()) {
                        wifiScanResults.removeAll { it.substringBefore('|') == ssid }
                        wifiScanResults.add("$ssid|$rssi|$channel|$security")
                        wifiScanResults.sortByDescending {
                            it.split("|").getOrNull(1)?.toIntOrNull() ?: -127
                        }
                    }
                    wifiScanStatus = "${wifiScanResults.size} redes recebidas"
                    broadcastState()
                }
                message == "WIFISCAN_END" || message.startsWith("WIFISCAN_END|") -> {
                    wifiScanStatus = if (wifiScanResults.isEmpty()) {
                        "Nenhuma rede encontrada"
                    } else {
                        "${wifiScanResults.size} redes encontradas"
                    }
                    broadcastState()
                }
                message.startsWith("WIFI CONNECTED|") -> {
                    val parts = message.split("|")
                    esp32WifiState = "Conectado"
                    esp32WifiSsid = parts.getOrNull(1).orEmpty()
                    esp32WifiIp = parts.getOrNull(2).orEmpty()
                    broadcastState()
                    scheduleArtworkUploadIfNeeded()
                }
                message.startsWith("WIFI STATUS|") -> {
                    val parts = message.split("|")
                    val connected = parts.getOrNull(1) == "CONNECTED"
                    esp32WifiState = if (connected) "Conectado" else "Desconectado"
                    esp32WifiSsid = parts.getOrNull(2).orEmpty()
                    esp32WifiIp = if (connected) parts.getOrNull(3).orEmpty() else ""
                    broadcastState()
                    scheduleArtworkUploadIfNeeded()
                }
                message.startsWith("WIFI FAILED|") -> {
                    esp32WifiState = "Falha ao conectar"
                    esp32WifiSsid = message.substringAfter('|', "")
                    esp32WifiIp = ""
                    broadcastState()
                }
                message == "WIFI FORGOTTEN" -> {
                    esp32WifiState = "Rede salva removida"
                    esp32WifiSsid = ""
                    esp32WifiIp = ""
                    broadcastState()
                }
                message.startsWith("WIFI ERROR|") -> {
                    esp32WifiState = "Erro: ${message.substringAfter('|')}"
                    broadcastState()
                }
                message.startsWith("PHOTO SHARE|") -> {
                    val parts = message.split("|")
                    if (parts.getOrNull(1) == "READY") {
                        val ip = parts.getOrNull(2).orEmpty()
                        val token = parts.getOrNull(3).orEmpty()
                        esp32WifiIp = ip
                        broadcastPhotoSession(ip = ip, token = token)
                    } else {
                        val reason = parts.drop(2).joinToString(" ").ifBlank { "Arepo não ficou pronto" }
                        broadcastPhotoSession(error = reason)
                    }
                }
                message.startsWith("CMD|", ignoreCase = true) -> processEsp32Command(message)
            }
        }
    }

    private fun processEsp32Command(raw: String) {
        val command = raw.split("|").getOrNull(1)?.trim()?.uppercase(Locale.US) ?: return
        val success = when (command) {
            "MEDIA_PLAY_PAUSE" -> mediaController.playPause()
            "MEDIA_PLAY" -> mediaController.play()
            "MEDIA_PAUSE" -> mediaController.pause()
            "MEDIA_NEXT" -> mediaController.next()
            "MEDIA_PREVIOUS" -> mediaController.previous()
            "VOLUME_UP" -> mediaController.volumeUp()
            "VOLUME_DOWN" -> mediaController.volumeDown()
            "MEDIA_STATUS" -> true
            else -> false
        }
        queueMessage("CMD_RESULT|$command|${if (success) "OK" else "ERROR"}")
        handler.postDelayed({ sendMediaState(includeVolume = true) }, 350L)
    }

    private fun syncAllPhoneData() {
        queueMessage("PHONE|CONNECTED|${sanitize(Build.MANUFACTURER + " " + Build.MODEL).take(40)}")
        syncTime()
        sendBattery()
        queueMessage("WIFISTATUS")
        sendMediaState(includeVolume = true)
    }

    private fun syncTime() {
        val now = Date()
        val time = SimpleDateFormat("HH:mm", Locale.getDefault()).format(now)
        val date = SimpleDateFormat("yyyy-MM-dd", Locale.US).format(now)
        queueMessage("TIME|$time|$date")
    }

    private fun sendBattery() {
        val intent = registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED)) ?: return
        val level = intent.getIntExtra(BatteryManager.EXTRA_LEVEL, -1)
        val scale = intent.getIntExtra(BatteryManager.EXTRA_SCALE, -1)
        if (level < 0 || scale <= 0) return
        val percent = level * 100 / scale
        val status = when (intent.getIntExtra(BatteryManager.EXTRA_STATUS, -1)) {
            BatteryManager.BATTERY_STATUS_CHARGING -> "CHARGING"
            BatteryManager.BATTERY_STATUS_FULL -> "FULL"
            BatteryManager.BATTERY_STATUS_DISCHARGING -> "DISCHARGING"
            BatteryManager.BATTERY_STATUS_NOT_CHARGING -> "NOT_CHARGING"
            else -> "UNKNOWN"
        }
        queueMessage("BATTERY|$percent|$status")
    }

    private fun sendMediaState(includeVolume: Boolean) {
        val info = mediaController.getMediaInfo()
        val artist = sanitize(info.artist).ifBlank { "Desconhecido" }.take(40)
        val title = sanitize(info.title).ifBlank { "Sem mídia" }.take(60)
        val album = sanitize(info.album).ifBlank { "-" }.take(50)
        val playback = when {
            !info.active -> "INACTIVE"
            info.playing -> "PLAYING"
            else -> "PAUSED"
        }
        queueMessage(
            "MEDIA|$artist|$title|$album|$playback|" +
                "${info.positionMs.coerceAtLeast(-1L)}|${info.durationMs.coerceAtLeast(-1L)}"
        )
        if (includeVolume) queueMessage("VOLUME|${mediaController.getVolumePercent()}")
    }

    private fun installNotificationBridge() {
        PhoneNotificationListener.notificationCallback = { notification ->
            if (gattReady && isConnected) {
                val app = sanitize(notification.appName).take(24)
                val title = sanitize(notification.title).take(40)
                val text = sanitize(notification.text).take(120)
                if (text.isNotBlank()) queueMessage("NOTIFY|$app|$title|$text")
            }
        }
    }

    private fun sanitize(value: String): String {
        return value
            .replace("|", "/")
            .replace("\n", " ")
            .replace("\r", " ")
            .replace(Regex("\\s+"), " ")
            .trim()
    }

    private fun scheduleArtworkUploadIfNeeded() {
        if (
            esp32WifiIp.isBlank() ||
            artworkUploadRunning ||
            System.currentTimeMillis() < artworkRetryAfterMs
        ) return

        val info = mediaController.getMediaInfo()
        val artwork = info.artwork ?: return
        if (info.title.isBlank()) return
        val key = listOf(info.packageName, info.title, info.album, info.durationMs.toString())
            .joinToString("|")
        if (key == lastArtworkUploadedKey || key == lastArtworkScheduledKey) return

        val targetIp = esp32WifiIp
        lastArtworkScheduledKey = key
        artworkUploadRunning = true
        artworkExecutor.execute {
            var scaledArtwork: Bitmap? = null
            val success = try {
                val scaled = Bitmap.createBitmap(COVER_SIZE_PX, COVER_SIZE_PX, Bitmap.Config.ARGB_8888)
                Canvas(scaled).drawBitmap(
                    artwork,
                    null,
                    Rect(0, 0, COVER_SIZE_PX, COVER_SIZE_PX),
                    Paint(Paint.FILTER_BITMAP_FLAG)
                )
                scaled.setPixel(0, 0, Color.TRANSPARENT)
                scaledArtwork = scaled
                val output = ByteArrayOutputStream()
                scaled.compress(Bitmap.CompressFormat.PNG, 100, output) &&
                    uploadArtworkPng(targetIp, output.toByteArray())
            } catch (_: Exception) {
                false
            } finally {
                scaledArtwork?.takeIf { it !== artwork && !it.isRecycled }?.recycle()
            }
            handler.post {
                artworkUploadRunning = false
                if (success) {
                    lastArtworkUploadedKey = key
                    artworkRetryAfterMs = 0L
                } else {
                    lastArtworkScheduledKey = ""
                    artworkRetryAfterMs = System.currentTimeMillis() + 8_000L
                }
            }
        }
    }

    private fun uploadArtworkPng(ip: String, pngData: ByteArray): Boolean {
        if (pngData.isEmpty()) return false
        val boundary = "MiniOSCoverBoundary"
        val header = (
            "--$boundary\r\n" +
                "Content-Disposition: form-data; name=\"file\"; filename=\"album_current.png\"\r\n" +
                "Content-Type: image/png\r\n\r\n"
            ).toByteArray(Charsets.UTF_8)
        val footer = "\r\n--$boundary--\r\n".toByteArray(Charsets.UTF_8)
        val connection = URL("http://$ip:$COVER_SERVER_PORT/cover").openConnection() as HttpURLConnection
        return try {
            connection.requestMethod = "POST"
            connection.connectTimeout = 3_000
            connection.readTimeout = 5_000
            connection.doOutput = true
            connection.useCaches = false
            connection.setRequestProperty("Content-Type", "multipart/form-data; boundary=$boundary")
            connection.setFixedLengthStreamingMode(header.size + pngData.size + footer.size)
            DataOutputStream(connection.outputStream).use { stream ->
                stream.write(header)
                stream.write(pngData)
                stream.write(footer)
                stream.flush()
            }
            connection.responseCode in 200..299
        } catch (_: Exception) {
            false
        } finally {
            connection.disconnect()
        }
    }
}
