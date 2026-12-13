package com.auramp.launcher

import android.app.Activity
import android.os.Bundle
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import com.auramp.preview.MeshPreviewView
import java.io.DataInputStream
import java.io.File

class ModelPreviewActivity : Activity() {
    private var preview: MeshPreviewView? = null
    private var resumed = false

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        val ide = intent.getStringExtra("ide")
        val layout = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(12, 12, 12, 12)
            addView(Button(context).apply {
                text = "Close preview"
                setOnClickListener { finish() }
            })
        }
        val status = TextView(this).apply { text = "Reading preview assets…" }
        val canvas = FrameLayout(this)
        layout.addView(status)
        layout.addView(canvas, LinearLayout.LayoutParams(-1, 0, 1f))
        setContentView(layout)

        Thread {
            try {
                val mesh = if (ide == null) readAsset("dff") else null
                val texture = if (ide == null) readAsset("txd") else null
                runOnUiThread {
                    if (isFinishing || isDestroyed) return@runOnUiThread
                    try {
                        status.text = if (ide == null) "DFF + TXD · Model preview" else "Map section preview"
                        val listener = MeshPreviewView.ErrorListener { message ->
                            if (!isDestroyed) status.text = message
                        }
                        val view = if (ide == null) {
                            MeshPreviewView(this, requireNotNull(mesh), requireNotNull(texture), listener)
                        } else {
                            MeshPreviewView(this, ide, requireNotNull(intent.getStringExtra("ipl")),
                                requireNotNull(intent.getStringExtra("img")), listener)
                        }
                        preview = view
                        canvas.addView(view, FrameLayout.LayoutParams(-1, -1))
                        if (!resumed) view.onPause()
                    } catch (error: RuntimeException) {
                        status.text = error.localizedMessage ?: "Could not open OpenGL ES preview."
                    } catch (_: UnsatisfiedLinkError) {
                        status.text = "Native model preview is unavailable on this device."
                    }
                }
            } catch (error: Exception) {
                runOnUiThread {
                    if (!isDestroyed) status.text = error.localizedMessage ?: "Could not read assets."
                }
            }
        }.start()
    }

    private fun readAsset(key: String): ByteArray {
        val file = File(requireNotNull(intent.getStringExtra(key)))
        val length = file.length()
        require(file.isFile && length in 1..64L * 1024 * 1024) {
            "The ${key.uppercase()} file must be readable and at most 64 MiB."
        }
        val bytes = ByteArray(length.toInt())
        DataInputStream(file.inputStream()).use {
            it.readFully(bytes)
            require(it.read() == -1) { "Asset changed during import." }
        }
        return bytes
    }

    override fun onResume() {
        super.onResume()
        resumed = true
        preview?.onResume()
    }

    override fun onPause() {
        resumed = false
        preview?.onPause()
        super.onPause()
    }
}
