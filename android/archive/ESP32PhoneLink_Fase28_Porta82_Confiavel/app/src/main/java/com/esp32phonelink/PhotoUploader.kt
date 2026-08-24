package com.esp32phonelink

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ImageDecoder
import android.graphics.Matrix
import android.graphics.Paint
import android.media.ExifInterface
import android.net.Uri
import android.os.Build
import android.provider.OpenableColumns
import android.util.Base64
import java.io.ByteArrayOutputStream
import java.net.HttpURLConnection
import java.net.URL

object PhotoUploader {
    private const val TARGET_WIDTH = 480
    private const val TARGET_HEIGHT = 320
    private const val JPEG_QUALITY = 88
    private const val CONNECT_TIMEOUT_MS = 10_000
    private const val READ_TIMEOUT_MS = 45_000
    private const val PHOTO_SERVER_PORT = 82

    data class Result(val success: Boolean, val message: String)

    fun upload(
        context: Context,
        uri: Uri,
        ip: String,
        token: String,
        onProgress: (Int) -> Unit = {}
    ): Result {
        return try {
            if (!isValidIpv4(ip)) return Result(false, "IP do Arepo indisponível")
            if (token.isBlank()) return Result(false, "Sessão de envio não autorizada")
            val fileName = jpegFileName(queryFileName(context, uri))
            val mimeType = context.contentResolver.getType(uri).orEmpty()
            if (mimeType.isNotBlank() && !mimeType.startsWith("image/")) {
                return Result(false, "O arquivo escolhido não é uma imagem")
            }
            val bytes = prepareForArepo(context, uri)
                ?: return Result(false, "Não foi possível preparar a foto")
            uploadBytes(ip, token, fileName, "image/jpeg", bytes, onProgress)
        } catch (error: Exception) {
            Result(false, "Falha ao ler a foto: ${error.message ?: "sem acesso"}")
        }
    }

    private fun uploadBytes(
        ip: String,
        token: String,
        fileName: String,
        mimeType: String,
        bytes: ByteArray,
        onProgress: (Int) -> Unit
    ): Result {
        val boundary = "ArepoPhoto${System.currentTimeMillis()}"
        val header = (
            "--$boundary\r\n" +
                "Content-Disposition: form-data; name=\"file\"; filename=\"$fileName\"\r\n" +
                "Content-Type: $mimeType\r\n\r\n"
            ).toByteArray(Charsets.UTF_8)
        val footer = "\r\n--$boundary--\r\n".toByteArray(Charsets.UTF_8)
        val contentLength = header.size + bytes.size + footer.size
        var connection: HttpURLConnection? = null
        return try {
            connection = URL(
                "http://$ip:$PHOTO_SERVER_PORT/upload?size=${bytes.size}"
            ).openConnection() as HttpURLConnection
            val auth = Base64.encodeToString(
                "arepo:$token".toByteArray(),
                Base64.NO_WRAP
            )
            connection.requestMethod = "POST"
            connection.connectTimeout = CONNECT_TIMEOUT_MS
            connection.readTimeout = READ_TIMEOUT_MS
            connection.doOutput = true
            connection.setRequestProperty("Authorization", "Basic $auth")
            connection.setRequestProperty("Content-Type", "multipart/form-data; boundary=$boundary")
            connection.setFixedLengthStreamingMode(contentLength)
            connection.outputStream.use { output ->
                output.write(header)
                val chunkSize = 4 * 1024
                var sent = 0
                var lastProgress = -1
                while (sent < bytes.size) {
                    val count = minOf(chunkSize, bytes.size - sent)
                    output.write(bytes, sent, count)
                    sent += count
                    val progress = (sent * 100L / bytes.size).toInt()
                    if (progress != lastProgress) {
                        lastProgress = progress
                        onProgress(progress)
                    }
                }
                output.write(footer)
                output.flush()
            }
            val code = connection.responseCode
            val response = (
                if (code in 200..299) connection.inputStream else connection.errorStream
            )?.bufferedReader()?.use { it.readText() }.orEmpty()
            if (code in 200..299) {
                Result(true, "Foto otimizada e salva no cartão SD")
            } else {
                val detail = response.take(100).ifBlank { "HTTP $code" }
                Result(false, "Envio recusado: $detail")
            }
        } catch (error: Exception) {
            Result(false, "Falha no envio: ${error.message ?: "sem resposta"}")
        } finally {
            connection?.disconnect()
        }
    }

    private fun prepareForArepo(context: Context, uri: Uri): ByteArray? {
        val decoded = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            decodeModernImage(context, uri)
        } else {
            decodeLegacyImage(context, uri)
        } ?: return null

        return cropAndCompress(decoded)
    }

    private fun decodeModernImage(context: Context, uri: Uri): Bitmap? {
        val source = ImageDecoder.createSource(context.contentResolver, uri)
        return ImageDecoder.decodeBitmap(source) { decoder, info, _ ->
            decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
            decoder.isMutableRequired = false
            var sampleSize = 1
            while (
                info.size.width / (sampleSize * 2) >= TARGET_WIDTH &&
                info.size.height / (sampleSize * 2) >= TARGET_HEIGHT
            ) {
                sampleSize *= 2
            }
            decoder.setTargetSampleSize(sampleSize)
        }
    }

    private fun decodeLegacyImage(context: Context, uri: Uri): Bitmap? {
        val resolver = context.contentResolver
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        resolver.openInputStream(uri)?.use { BitmapFactory.decodeStream(it, null, bounds) }
            ?: return null
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null

        var sampleSize = 1
        while (
            bounds.outWidth / (sampleSize * 2) >= TARGET_WIDTH &&
            bounds.outHeight / (sampleSize * 2) >= TARGET_HEIGHT
        ) {
            sampleSize *= 2
        }

        val options = BitmapFactory.Options().apply {
            inSampleSize = sampleSize
            inPreferredConfig = Bitmap.Config.ARGB_8888
        }
        val decoded = resolver.openInputStream(uri)?.use {
            BitmapFactory.decodeStream(it, null, options)
        } ?: return null

        return applyExifOrientation(context, uri, decoded)
    }

    private fun cropAndCompress(decoded: Bitmap): ByteArray? {
        val outputBitmap = Bitmap.createBitmap(
            TARGET_WIDTH,
            TARGET_HEIGHT,
            Bitmap.Config.ARGB_8888
        )
        val canvas = Canvas(outputBitmap)
        canvas.drawColor(Color.BLACK)

        // Center-crop: fills all 480x320 pixels without black borders.
        val scale = maxOf(
            TARGET_WIDTH.toFloat() / decoded.width,
            TARGET_HEIGHT.toFloat() / decoded.height
        )
        val drawWidth = decoded.width * scale
        val drawHeight = decoded.height * scale
        val matrix = Matrix().apply {
            postScale(scale, scale)
            postTranslate(
                (TARGET_WIDTH - drawWidth) / 2f,
                (TARGET_HEIGHT - drawHeight) / 2f
            )
        }
        canvas.drawBitmap(
            decoded,
            matrix,
            Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
        )

        val output = ByteArrayOutputStream(256 * 1024)
        val compressed = outputBitmap.compress(
            Bitmap.CompressFormat.JPEG,
            JPEG_QUALITY,
            output
        )

        outputBitmap.recycle()
        decoded.recycle()

        return if (compressed) output.toByteArray() else null
    }

    private fun applyExifOrientation(
        context: Context,
        uri: Uri,
        bitmap: Bitmap
    ): Bitmap {
        val orientation = try {
            context.contentResolver.openInputStream(uri)?.use {
                ExifInterface(it).getAttributeInt(
                    ExifInterface.TAG_ORIENTATION,
                    ExifInterface.ORIENTATION_NORMAL
                )
            } ?: ExifInterface.ORIENTATION_NORMAL
        } catch (_: Exception) {
            ExifInterface.ORIENTATION_NORMAL
        }

        val matrix = Matrix()
        when (orientation) {
            ExifInterface.ORIENTATION_FLIP_HORIZONTAL -> matrix.setScale(-1f, 1f)
            ExifInterface.ORIENTATION_ROTATE_180 -> matrix.setRotate(180f)
            ExifInterface.ORIENTATION_FLIP_VERTICAL -> matrix.setScale(1f, -1f)
            ExifInterface.ORIENTATION_TRANSPOSE -> {
                matrix.setRotate(90f)
                matrix.postScale(-1f, 1f)
            }
            ExifInterface.ORIENTATION_ROTATE_90 -> matrix.setRotate(90f)
            ExifInterface.ORIENTATION_TRANSVERSE -> {
                matrix.setRotate(-90f)
                matrix.postScale(-1f, 1f)
            }
            ExifInterface.ORIENTATION_ROTATE_270 -> matrix.setRotate(-90f)
            else -> return bitmap
        }

        return Bitmap.createBitmap(
            bitmap,
            0,
            0,
            bitmap.width,
            bitmap.height,
            matrix,
            true
        )
    }

    private fun queryFileName(context: Context, uri: Uri): String {
        var result = "foto.jpg"
        context.contentResolver.query(
            uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null
        )?.use { cursor ->
            if (cursor.moveToFirst()) result = cursor.getString(0) ?: result
        }
        return result.replace(Regex("[^A-Za-z0-9._-]"), "_")
            .take(80).ifBlank { "foto.jpg" }
    }

    private fun jpegFileName(original: String): String {
        val base = original.substringBeforeLast('.').take(64).ifBlank { "foto" }
        return "${base}_arepo.jpg"
    }

    private fun isValidIpv4(ip: String): Boolean {
        val parts = ip.split('.')
        return parts.size == 4 && parts.all { part ->
            part.isNotEmpty() && part.length <= 3 && part.toIntOrNull() in 0..255
        }
    }
}
