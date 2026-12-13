package com.auramp.launcher

import android.app.Activity
import android.os.Bundle
import android.view.Gravity
import android.view.MotionEvent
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
                val game = GameplayNative(
                    requireNotNull(intent.getStringExtra("ide")),
                    requireNotNull(intent.getStringExtra("ipl")),
                    requireNotNull(intent.getStringExtra("img")),
                    requireNotNull(intent.getStringArrayExtra("cols")),
                    intent.getDoubleExtra("x", 0.0), intent.getDoubleExtra("y", 0.0),
                    intent.getDoubleExtra("z", 0.0), intent.getIntExtra("interior", 0))
                runOnUiThread {
                    if (isDestroyed || isFinishing) { game.close(); return@runOnUiThread }
                    try {
                        val view = GameplayView(this, game)
                        gameView = view
                        root.removeAllViews()
                        root.addView(view, FrameLayout.LayoutParams(-1, -1))
                        val jump = Button(this).apply {
                            text = "Jump"
                            setOnTouchListener { _, event ->
                                when (event.actionMasked) {
                                    MotionEvent.ACTION_DOWN -> view.setJump(true)
                                    MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> view.setJump(false)
                                }
                                true
                            }
                        }
                        root.addView(jump, FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM or Gravity.END))
                        root.addView(Button(this).apply {
                            text = "Exit"
                            setOnClickListener { finish() }
                        }, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.END))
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
