package com.auramp.launcher

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.provider.DocumentsContract
import com.auramp.preview.GameplayNative
import com.auramp.preview.CompanionViewFactory
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel
import java.io.File
import java.io.IOException

class MainActivity : FlutterActivity() {
    private var folderResult: MethodChannel.Result? = null

    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        flutterEngine.platformViewsController.registry.registerViewFactory(
            CompanionViewFactory.TYPE, CompanionViewFactory(flutterEngine.dartExecutor.binaryMessenger))
        MethodChannel(flutterEngine.dartExecutor.binaryMessenger, "com.auramp.launcher/client")
            .setMethodCallHandler { call, result ->
                when (call.method) {
                    "gta" -> result.success(openGta())
                    "hasValriseClient" -> result.success(hasValriseClient(call.arguments as? String))
                    "gameDirectoryReady" -> {
                        val directory = call.arguments as? String
                        Thread {
                            try {
                                val ready = directory != null && GameplayNative.gameDirectoryReady(directory)
                                runOnUiThread { result.success(ready) }
                            } catch (_: LinkageError) {
                                runOnUiThread { result.error("NATIVE_GAMEPLAY", "Native gameplay unavailable.", null) }
                            }
                        }.start()
                    }
                    "gameDirectoryValidationError" -> {
                        val directory = call.arguments as? String
                        Thread {
                            try {
                                val error = if (directory.isNullOrBlank()) "Invalid game directory."
                                    else GameplayNative.gameDirectoryValidationError(directory)
                                runOnUiThread { result.success(error) }
                            } catch (error: Exception) {
                                runOnUiThread { result.error("GAMEPLAY_ASSETS", error.localizedMessage, null) }
                            } catch (_: LinkageError) {
                                runOnUiThread { result.error("NATIVE_GAMEPLAY", "Native gameplay unavailable.", null) }
                            }
                        }.start()
                    }
                    "playServer" -> {
                        val directory = call.argument<String>("gameDir")
                        val host = call.argument<String>("host")
                        val port = call.argument<Int>("port")
                        val nickname = call.argument<String>("nickname")
                        if (directory.isNullOrBlank() || host.isNullOrBlank() ||
                            port == null || port !in 1..65535 || nickname.isNullOrBlank()) {
                            result.error("GAME_SERVER", "Invalid server or game folder.", null)
                        } else {
                            startActivity(Intent(this, GameplayActivity::class.java)
                                .putExtra("gameDir", directory).putExtra("host", host)
                                .putExtra("port", port).putExtra("nickname", nickname))
                            result.success(null)
                        }
                    }
                    "playGameDirectory" -> {
                        val directory = call.argument<String>("gameDir")
                        val x = call.argument<Number>("x")?.toDouble()
                        val y = call.argument<Number>("y")?.toDouble()
                        val z = call.argument<Number>("z")?.toDouble()
                        val interior = call.argument<Int>("interior") ?: 0
                        if (directory.isNullOrBlank() || x == null || y == null || z == null ||
                            !x.isFinite() || !y.isFinite() || !z.isFinite() || interior !in 0..255) {
                            result.error("GAMEPLAY_ASSETS", "Invalid game folder or spawn.", null)
                        } else {
                            startActivity(Intent(this, GameplayActivity::class.java)
                                .putExtra("gameDir", directory)
                                .putExtra("x", x).putExtra("y", y).putExtra("z", z)
                                .putExtra("interior", interior))
                            result.success(null)
                        }
                    }
                    "playWorld" -> {
                        val ide = call.argument<String>("ide")
                        val ipl = call.argument<String>("ipl")
                        val img = call.argument<String>("img")
                        val cols = call.argument<List<String>>("cols")
                        val x = call.argument<Number>("x")?.toDouble()
                        val y = call.argument<Number>("y")?.toDouble()
                        val z = call.argument<Number>("z")?.toDouble()
                        val interior = call.argument<Int>("interior") ?: 0
                        if (ide.isNullOrBlank() || ipl.isNullOrBlank() || img.isNullOrBlank() ||
                            cols.isNullOrEmpty() || cols.size > 32 || cols.any { it.isBlank() } ||
                            x == null || y == null || z == null ||
                            !x.isFinite() || !y.isFinite() || !z.isFinite() || interior !in 0..255) {
                            result.error("GAMEPLAY_ASSETS", "Select map and collision files and valid spawn coordinates.", null)
                        } else {
                            startActivity(Intent(this, GameplayActivity::class.java)
                                .putExtra("ide", ide).putExtra("ipl", ipl).putExtra("img", img)
                                .putExtra("cols", cols.toTypedArray())
                                .putExtra("x", x).putExtra("y", y).putExtra("z", z)
                                .putExtra("interior", interior)
                                .putExtra("characterDff", call.argument<String>("characterDff"))
                                .putExtra("characterTxd", call.argument<String>("characterTxd"))
                                .putExtra("characterIfp", call.argument<String>("characterIfp"))
                                .putExtra("vehicleDff", call.argument<String>("vehicleDff"))
                                .putExtra("vehicleTxd", call.argument<String>("vehicleTxd")))
                            result.success(null)
                        }
                    }
                    "previewWorld" -> {
                        val ide = call.argument<String>("ide")
                        val ipl = call.argument<String>("ipl")
                        val img = call.argument<String>("img")
                        if (ide.isNullOrEmpty() || ipl.isNullOrEmpty() || img.isNullOrEmpty()) {
                            result.error("PREVIEW_ASSETS", "Select IDE, IPL and IMG files.", null)
                        } else {
                            startActivity(Intent(this, ModelPreviewActivity::class.java)
                                .putExtra("ide", ide).putExtra("ipl", ipl).putExtra("img", img))
                            result.success(null)
                        }
                    }
                    "preview" -> {
                        val dff = call.argument<String>("dff")
                        val txd = call.argument<String>("txd")
                        if (dff.isNullOrEmpty() || txd.isNullOrEmpty()) {
                            result.error("PREVIEW_ASSETS", "Select a DFF and a TXD.", null)
                        } else {
                            startActivity(Intent(this, ModelPreviewActivity::class.java)
                                .putExtra("dff", dff).putExtra("txd", txd))
                            result.success(null)
                        }
                    }
                    "folder" -> pickFolder(result)
                    else -> result.notImplemented()
                }
            }
    }

    private fun hasValriseClient(configured: String?): Boolean? {
        if (configured.isNullOrBlank() || configured == packageName) return false
        return try {
            packageManager.getLaunchIntentForPackage(configured) != null
        } catch (_: SecurityException) {
            null
        }
    }

    private fun openGta(): Boolean = try {
        val intent = packageManager.getLaunchIntentForPackage("com.rockstargames.gtasa")
        if (intent == null) false else {
            startActivity(intent)
            true
        }
    } catch (_: RuntimeException) {
        false
    }

    private fun pickFolder(result: MethodChannel.Result) {
        if (folderResult != null) {
            result.error("PICKER_BUSY", "A folder picker is already open.", null)
            return
        }
        try {
            folderResult = result
            startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION), FOLDER_REQUEST)
        } catch (error: RuntimeException) {
            folderResult = null
            result.error("PICKER_FAILED", error.localizedMessage, null)
        }
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != FOLDER_REQUEST) return
        val result = folderResult ?: return
        val tree = data?.data
        if (resultCode != Activity.RESULT_OK || tree == null) {
            folderResult = null
            result.success(null)
            return
        }
        Thread {
            var staged: File? = null
            try {
                val folder = File(cacheDir, "aura-folder-" + java.util.UUID.randomUUID()).apply {
                    if (!mkdir()) throw IOException("Could not create a temporary folder.")
                }
                staged = folder
                copyTree(tree, DocumentsContract.getTreeDocumentId(tree), folder)
                runOnUiThread {
                    folderResult = null
                    result.success(folder.absolutePath)
                }
            } catch (error: Exception) {
                staged?.deleteRecursively()
                runOnUiThread {
                    folderResult = null
                    result.error("FOLDER_READ_FAILED", error.localizedMessage, null)
                }
            }
        }.start()
    }

    private fun copyTree(tree: Uri, documentId: String, destination: File) {
        val children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, documentId)
        val columns = arrayOf(
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE,
        )
        val cursor = contentResolver.query(children, columns, null, null, null)
            ?: throw IOException("The selected storage provider did not return any folder data.")
        val rows = cursor.use {
            buildList {
                while (it.moveToNext()) add(Triple(it.getString(0), it.getString(1), it.getString(2)))
            }
        }
        for ((id, name, type) in rows) {
            if (name.isBlank() || name == "." || name == ".." || name.contains('/') || name.contains('\\')) {
                throw IOException("The selected folder contains an invalid file name.")
            }
            val target = File(destination, name)
            if (target.exists()) throw IOException("Duplicate file name in the selected folder.")
            if (type == DocumentsContract.Document.MIME_TYPE_DIR) {
                if (!target.mkdir()) throw IOException("Could not create a temporary folder.")
                copyTree(tree, id, target)
            } else {
                val file = DocumentsContract.buildDocumentUriUsingTree(tree, id)
                val input = contentResolver.openInputStream(file)
                    ?: throw IOException("Could not read $name.")
                input.use { stream -> target.outputStream().use { stream.copyTo(it) } }
            }
        }
    }

    private companion object {
        const val FOLDER_REQUEST = 4108
    }
}
