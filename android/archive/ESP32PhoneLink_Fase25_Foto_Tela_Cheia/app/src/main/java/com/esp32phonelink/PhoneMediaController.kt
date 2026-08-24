package com.esp32phonelink

import android.content.ComponentName
import android.content.Context
import android.graphics.Bitmap
import android.media.AudioManager
import android.media.MediaMetadata
import android.media.session.MediaController
import android.media.session.MediaSessionManager
import android.media.session.PlaybackState
import android.os.SystemClock

class PhoneMediaController(
    private val context: Context
) {

    // ========================================================
    // MEDIA SESSION MANAGER
    // ========================================================

    private val mediaSessionManager =
        context.getSystemService(
            Context.MEDIA_SESSION_SERVICE
        ) as MediaSessionManager

    // ========================================================
    // AUDIO MANAGER
    // ========================================================

    private val audioManager =
        context.getSystemService(
            Context.AUDIO_SERVICE
        ) as AudioManager

    // ========================================================
    // NOTIFICATION LISTENER COMPONENT
    //
    // O acesso às MediaSessions é concedido através do nosso
    // NotificationListenerService já autorizado.
    // ========================================================

    private val notificationListenerComponent =
        ComponentName(
            context,
            PhoneNotificationListener::class.java
        )

    // ========================================================
    // RETORNA SESSÕES DE MÍDIA ATIVAS
    // ========================================================

    private fun getActiveControllers():
            List<MediaController> {

        return try {

            mediaSessionManager
                .getActiveSessions(
                    notificationListenerComponent
                )

        } catch (
            exception: SecurityException
        ) {

            emptyList()
        }
    }

    // ========================================================
    // ESCOLHE UMA SESSÃO PRINCIPAL
    //
    // Prioridade:
    // 1. PLAYING
    // 2. BUFFERING
    // 3. PAUSED
    // 4. primeira sessão encontrada
    // ========================================================

    private fun getPrimaryController():
            MediaController? {

        val controllers =
            getActiveControllers()

        if (controllers.isEmpty()) {
            return null
        }

        controllers.firstOrNull {
            it.playbackState?.state ==
                    PlaybackState.STATE_PLAYING
        }?.let {
            return it
        }

        controllers.firstOrNull {
            it.playbackState?.state ==
                    PlaybackState.STATE_BUFFERING
        }?.let {
            return it
        }

        controllers.firstOrNull {
            it.playbackState?.state ==
                    PlaybackState.STATE_PAUSED
        }?.let {
            return it
        }

        return controllers.firstOrNull()
    }

    // ========================================================
    // PLAY / PAUSE
    // ========================================================

    fun playPause():
            Boolean {

        val controller =
            getPrimaryController()
                ?: return false

        val state =
            controller
                .playbackState
                ?.state

        val controls =
            controller
                .transportControls

        return try {

            when (state) {

                PlaybackState.STATE_PLAYING,
                PlaybackState.STATE_BUFFERING -> {

                    controls.pause()
                }

                else -> {

                    controls.play()
                }
            }

            true

        } catch (
            exception: Exception
        ) {

            false
        }
    }

    // ========================================================
    // PLAY
    // ========================================================

    fun play():
            Boolean {

        val controller =
            getPrimaryController()
                ?: return false

        return try {

            controller
                .transportControls
                .play()

            true

        } catch (
            exception: Exception
        ) {

            false
        }
    }

    // ========================================================
    // PAUSE
    // ========================================================

    fun pause():
            Boolean {

        val controller =
            getPrimaryController()
                ?: return false

        return try {

            controller
                .transportControls
                .pause()

            true

        } catch (
            exception: Exception
        ) {

            false
        }
    }

    // ========================================================
    // NEXT
    // ========================================================

    fun next():
            Boolean {

        val controller =
            getPrimaryController()
                ?: return false

        return try {

            controller
                .transportControls
                .skipToNext()

            true

        } catch (
            exception: Exception
        ) {

            false
        }
    }

    // ========================================================
    // PREVIOUS
    // ========================================================

    fun previous():
            Boolean {

        val controller =
            getPrimaryController()
                ?: return false

        return try {

            controller
                .transportControls
                .skipToPrevious()

            true

        } catch (
            exception: Exception
        ) {

            false
        }
    }

    // ========================================================
    // VOLUME +
    // ========================================================

    fun volumeUp():
            Boolean {

        return try {

            audioManager
                .adjustStreamVolume(
                    AudioManager.STREAM_MUSIC,
                    AudioManager.ADJUST_RAISE,
                    AudioManager.FLAG_SHOW_UI
                )

            true

        } catch (
            exception: Exception
        ) {

            false
        }
    }

    // ========================================================
    // VOLUME -
    // ========================================================

    fun volumeDown():
            Boolean {

        return try {

            audioManager
                .adjustStreamVolume(
                    AudioManager.STREAM_MUSIC,
                    AudioManager.ADJUST_LOWER,
                    AudioManager.FLAG_SHOW_UI
                )

            true

        } catch (
            exception: Exception
        ) {

            false
        }
    }

    // ========================================================
    // VOLUME ATUAL EM %
    // ========================================================

    fun getVolumePercent():
            Int {

        val current =
            audioManager
                .getStreamVolume(
                    AudioManager.STREAM_MUSIC
                )

        val maximum =
            audioManager
                .getStreamMaxVolume(
                    AudioManager.STREAM_MUSIC
                )

        if (maximum <= 0) {
            return 0
        }

        return (
                current * 100f / maximum
                ).toInt()
    }

    // ========================================================
    // MEDIA INFO
    // ========================================================

    fun getMediaInfo():
            MediaInfo {

        val controller =
            getPrimaryController()

        if (controller == null) {

            return MediaInfo(
                packageName = "",
                title = "",
                artist = "",
                album = "",
                active = false,
                playing = false,
                positionMs = -1L,
                durationMs = -1L,
                artwork = null
            )
        }

        val metadata =
            controller.metadata

        val title =
            metadata
                ?.getString(
                    MediaMetadata.METADATA_KEY_TITLE
                )
                .orEmpty()

        val artist =
            metadata
                ?.getString(
                    MediaMetadata.METADATA_KEY_ARTIST
                )
                .orEmpty()

        val album =
            metadata
                ?.getString(
                    MediaMetadata.METADATA_KEY_ALBUM
                )
                .orEmpty()

        val artwork =
            metadata?.getBitmap(
                MediaMetadata.METADATA_KEY_ALBUM_ART
            ) ?: metadata?.getBitmap(
                MediaMetadata.METADATA_KEY_ART
            ) ?: metadata?.getBitmap(
                MediaMetadata.METADATA_KEY_DISPLAY_ICON
            )

        val playing =
            controller
                .playbackState
                ?.state ==
                    PlaybackState.STATE_PLAYING

        val playbackState =
            controller.playbackState

        val active =
            when (playbackState?.state) {
                PlaybackState.STATE_PLAYING,
                PlaybackState.STATE_PAUSED,
                PlaybackState.STATE_BUFFERING,
                PlaybackState.STATE_CONNECTING,
                PlaybackState.STATE_FAST_FORWARDING,
                PlaybackState.STATE_REWINDING,
                PlaybackState.STATE_SKIPPING_TO_NEXT,
                PlaybackState.STATE_SKIPPING_TO_PREVIOUS,
                PlaybackState.STATE_SKIPPING_TO_QUEUE_ITEM -> true
                else -> false
            }

        val durationValue =
            metadata?.getLong(
                MediaMetadata.METADATA_KEY_DURATION
            ) ?: -1L

        val durationMs =
            if (durationValue > 0L) {
                durationValue
            } else {
                -1L
            }

        val rawPosition =
            playbackState?.position ?: -1L

        val estimatedPosition =
            if (
                rawPosition >= 0L &&
                playbackState != null &&
                (
                    playbackState.state == PlaybackState.STATE_PLAYING ||
                    playbackState.state == PlaybackState.STATE_BUFFERING
                ) &&
                playbackState.lastPositionUpdateTime > 0L
            ) {
                rawPosition +
                    (
                        (
                            SystemClock.elapsedRealtime() -
                                playbackState.lastPositionUpdateTime
                        ) * playbackState.playbackSpeed
                    ).toLong()
            } else {
                rawPosition
            }

        val positionMs =
            if (estimatedPosition < 0L) {
                -1L
            } else if (durationMs > 0L) {
                estimatedPosition.coerceIn(0L, durationMs)
            } else {
                estimatedPosition.coerceAtLeast(0L)
            }

        return MediaInfo(
            packageName =
                controller.packageName,

            title =
                title,

            artist =
                artist,

            album =
                album,

            active =
                active,

            playing =
                playing,

            positionMs =
                positionMs,

            durationMs =
                durationMs,

            artwork =
                artwork
        )
    }
}

// ============================================================
// MEDIA INFO MODEL
// ============================================================

data class MediaInfo(

    val packageName: String,

    val title: String,

    val artist: String,

    val album: String,

    val active: Boolean,

    val playing: Boolean,

    val positionMs: Long,

    val durationMs: Long,

    val artwork: Bitmap?
)
