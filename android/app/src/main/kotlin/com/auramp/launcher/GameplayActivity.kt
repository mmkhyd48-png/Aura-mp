package com.auramp.launcher

import android.app.Activity
import android.app.AlertDialog
import android.widget.LinearLayout
import android.widget.SeekBar
import android.os.Bundle
import android.view.Gravity
import android.widget.Button
import android.widget.FrameLayout
import android.widget.TextView
import com.auramp.preview.GameplayNative
import com.auramp.preview.GameplayView

class GameplayActivity : Activity() {
    private var gameView: GameplayView? = null
    private var resumed = false
    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        val root = FrameLayout(this)
        val status = TextView(this).apply { text = "Loading gameplay assets…" }
        root.addView(status)
        setContentView(root)
        Thread {
            try {
                val game = if (intent.hasExtra("gameDir")) GameplayNative.fromGameDirectory(
                    requireNotNull(intent.getStringExtra("gameDir")),
                    intent.getDoubleExtra("x", 0.0), intent.getDoubleExtra("y", 0.0),
                    intent.getDoubleExtra("z", 0.0), intent.getIntExtra("interior", 0)
                ) else GameplayNative(
                    requireNotNull(intent.getStringExtra("ide")),
                    requireNotNull(intent.getStringExtra("ipl")),
                    requireNotNull(intent.getStringExtra("img")),
                    requireNotNull(intent.getStringArrayExtra("cols")),
                    intent.getDoubleExtra("x", 0.0), intent.getDoubleExtra("y", 0.0),
                    intent.getDoubleExtra("z", 0.0), intent.getIntExtra("interior", 0),
                    intent.getStringExtra("characterDff"), intent.getStringExtra("characterTxd"), intent.getStringExtra("characterIfp"), intent.getStringExtra("vehicleDff"), intent.getStringExtra("vehicleTxd"))
                runOnUiThread {
                    if (isDestroyed || isFinishing) { game.close(); return@runOnUiThread }
                    try {
                        val prefs = getSharedPreferences("gameplay_controls", MODE_PRIVATE)
                        game.setInputSettings(prefs.getFloat("deadzone", 0f).toDouble(),
                            prefs.getFloat("sensitivity", 1f).toDouble())
                        val view = GameplayView(this, game)
                        gameView = view
                        root.removeAllViews()
                        root.addView(view, FrameLayout.LayoutParams(-1, -1))
                        root.addView(Button(this).apply {
                            text = "Exit"
                            setOnClickListener { finish() }
                        }, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.END))
                        root.addView(Button(this).apply {
                            text = "Controls"
                            setOnClickListener {
                                val panel = LinearLayout(this@GameplayActivity).apply { orientation = LinearLayout.VERTICAL }
                                val dead = SeekBar(this@GameplayActivity).apply {
                                    max = 50
                                    progress = (prefs.getFloat("deadzone", 0f) * 100).toInt()
                                }
                                val sensitivity = SeekBar(this@GameplayActivity).apply {
                                    max = 190
                                    progress = (prefs.getFloat("sensitivity", 1f) * 100).toInt() - 10
                                }
                                panel.addView(TextView(this@GameplayActivity).apply { text = "Joystick dead zone" })
                                panel.addView(dead)
                                panel.addView(TextView(this@GameplayActivity).apply { text = "Camera sensitivity" })
                                panel.addView(sensitivity)
                                AlertDialog.Builder(this@GameplayActivity).setTitle("Control settings")
                                    .setView(panel).setNegativeButton("Cancel", null)
                                    .setPositiveButton("Save") { _, _ ->
                                        val d = dead.progress / 100f
                                        val s = (sensitivity.progress + 10) / 100f
                                        try {
                                            game.setInputSettings(d.toDouble(), s.toDouble())
                                            prefs.edit().putFloat("deadzone", d).putFloat("sensitivity", s).apply()
                                        } catch (e: RuntimeException) {
                                            android.widget.Toast.makeText(this@GameplayActivity, "Controls unavailable", android.widget.Toast.LENGTH_SHORT).show()
                                        }
                                    }.show()
                            }
                        }, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START))
                        if (intent.hasExtra("vehicleDff") && intent.getStringExtra("vehicleDff") != null) {
                            root.addView(Button(this).apply {
                                text = "Enter / Exit vehicle"
                                setOnClickListener { view.toggleVehicle() }
                            }, FrameLayout.LayoutParams(-2, -2, Gravity.CENTER_VERTICAL or Gravity.END))
                        }
                        if (!resumed) view.onPause()
                    } catch (e: RuntimeException) {
                        game.close()
                        root.removeAllViews()
                        status.text = e.localizedMessage ?: "Gameplay view failed"
                        root.addView(status)
                    }
                }
            } catch (e: Exception) {
                runOnUiThread { if (!isDestroyed) status.text = e.localizedMessage ?: "Asset loading failed" }
            } catch (e: UnsatisfiedLinkError) {
                runOnUiThread { if (!isDestroyed) status.text = "Native gameplay unavailable" }
            }
        }.start()
    }
    override fun onResume() { super.onResume(); resumed = true; gameView?.onResume() }
    override fun onPause() { resumed = false; gameView?.onPause(); super.onPause() }
    override fun onDestroy() { gameView?.close(); gameView = null; super.onDestroy() }
}
