package com.esp32phonelink

import android.app.Notification
import android.content.ComponentName
import android.content.Context
import android.provider.Settings
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification

class PhoneNotificationListener : NotificationListenerService() {

    companion object {

        // ====================================================
        // ÚLTIMA NOTIFICAÇÃO CAPTURADA
        //
        // MainActivity poderá observar estes valores.
        // ====================================================

        var lastAppName: String = ""
            private set

        var lastTitle: String = ""
            private set

        var lastText: String = ""
            private set

        var lastPackageName: String = ""
            private set

        var notificationCounter: Long = 0
            private set

        // ====================================================
        // CALLBACK PARA A MAIN ACTIVITY
        //
        // Por enquanto é uma ponte simples dentro do processo.
        // ====================================================

        var notificationCallback:
                ((PhoneNotification) -> Unit)? = null

        // ====================================================
        // VERIFICA SE O ACESSO ÀS NOTIFICAÇÕES ESTÁ HABILITADO
        // ====================================================

        fun isNotificationAccessEnabled(
            context: Context
        ): Boolean {

            val enabledListeners =
                Settings.Secure.getString(
                    context.contentResolver,
                    "enabled_notification_listeners"
                ) ?: return false

            val componentName =
                ComponentName(
                    context,
                    PhoneNotificationListener::class.java
                )

            return enabledListeners.contains(
                componentName.flattenToString()
            )
        }
    }

    // ========================================================
    // SERVIÇO CONECTADO
    // ========================================================

    override fun onListenerConnected() {
        super.onListenerConnected()

        println(
            "PHONE LINK: Notification Listener connected"
        )
    }

    // ========================================================
    // SERVIÇO DESCONECTADO
    // ========================================================

    override fun onListenerDisconnected() {
        super.onListenerDisconnected()

        println(
            "PHONE LINK: Notification Listener disconnected"
        )
    }

    // ========================================================
    // NOVA NOTIFICAÇÃO
    // ========================================================

    override fun onNotificationPosted(
        sbn: StatusBarNotification?
    ) {
        super.onNotificationPosted(sbn)

        if (sbn == null) {
            return
        }

        // ----------------------------------------------------
        // Não encaminhar notificações do próprio Phone Link.
        // ----------------------------------------------------

        if (sbn.packageName == packageName) {
            return
        }

        val notification =
            sbn.notification ?: return

        val extras =
            notification.extras ?: return

        // ----------------------------------------------------
        // TÍTULO
        // ----------------------------------------------------

        val title =
            extras.getCharSequence(
                Notification.EXTRA_TITLE
            )
                ?.toString()
                ?.trim()
                .orEmpty()

        // ----------------------------------------------------
        // TEXTO PRINCIPAL
        // ----------------------------------------------------

        var text =
            extras.getCharSequence(
                Notification.EXTRA_TEXT
            )
                ?.toString()
                ?.trim()
                .orEmpty()

        // Algumas notificações utilizam BIG_TEXT.
        if (text.isBlank()) {

            text =
                extras.getCharSequence(
                    Notification.EXTRA_BIG_TEXT
                )
                    ?.toString()
                    ?.trim()
                    .orEmpty()
        }

        // ----------------------------------------------------
        // IGNORA NOTIFICAÇÕES SEM CONTEÚDO ÚTIL
        // ----------------------------------------------------

        if (
            title.isBlank() &&
            text.isBlank()
        ) {
            return
        }

        // ----------------------------------------------------
        // NOME DO APLICATIVO
        //
        // Exemplo:
        // com.whatsapp -> WhatsApp
        // ----------------------------------------------------

        val appName =
            getApplicationName(
                sbn.packageName
            )

        // ----------------------------------------------------
        // SANITIZAÇÃO PARA NOSSO PROTOCOLO
        //
        // Como "|" é nosso separador, ele não pode aparecer
        // dentro dos campos.
        // Também removemos quebras de linha.
        // ----------------------------------------------------

        val cleanApp =
            sanitizeField(
                appName
            )

        val cleanTitle =
            sanitizeField(
                title
            )

        val cleanText =
            sanitizeField(
                text
            )

        if (
            cleanTitle.isBlank() &&
            cleanText.isBlank()
        ) {
            return
        }

        // ----------------------------------------------------
        // CRIA OBJETO INTERNO
        // ----------------------------------------------------

        val phoneNotification =
            PhoneNotification(
                appName = cleanApp,
                title = cleanTitle,
                text = cleanText,
                packageName = sbn.packageName,
                postTime = sbn.postTime
            )

        // ----------------------------------------------------
        // GUARDA ESTADO
        // ----------------------------------------------------

        lastAppName =
            cleanApp

        lastTitle =
            cleanTitle

        lastText =
            cleanText

        lastPackageName =
            sbn.packageName

        notificationCounter++

        // ----------------------------------------------------
        // ENVIA PARA A MAIN ACTIVITY
        // ----------------------------------------------------

        notificationCallback
            ?.invoke(
                phoneNotification
            )

        // ----------------------------------------------------
        // LOG
        // ----------------------------------------------------

        println(
            "PHONE LINK NOTIFICATION: " +
                    "$cleanApp | " +
                    "$cleanTitle | " +
                    cleanText
        )
    }

    // ========================================================
    // NOME AMIGÁVEL DO APLICATIVO
    // ========================================================

    private fun getApplicationName(
        packageName: String
    ): String {

        return try {

            val applicationInfo =
                packageManager.getApplicationInfo(
                    packageName,
                    0
                )

            packageManager
                .getApplicationLabel(
                    applicationInfo
                )
                .toString()

        } catch (
            exception: Exception
        ) {

            packageName
        }
    }

    // ========================================================
    // SANITIZA CAMPO
    // ========================================================

    private fun sanitizeField(
        value: String
    ): String {

        return value
            .replace(
                "|",
                "/"
            )
            .replace(
                "\n",
                " "
            )
            .replace(
                "\r",
                " "
            )
            .replace(
                Regex("\\s+"),
                " "
            )
            .trim()
    }
}

// ============================================================
// MODELO INTERNO DA NOTIFICAÇÃO
// ============================================================

data class PhoneNotification(

    val appName: String,

    val title: String,

    val text: String,

    val packageName: String,

    val postTime: Long
)