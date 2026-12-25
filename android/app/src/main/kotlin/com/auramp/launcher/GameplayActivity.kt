package com.auramp.launcher

import android.app.Activity
import android.app.AlertDialog
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.SeekBar
import android.os.Bundle
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.widget.Button
import android.widget.FrameLayout
import android.widget.TextView
import android.widget.ProgressBar
import android.graphics.Canvas
import android.graphics.Bitmap
import android.graphics.RectF
import android.graphics.Paint
import android.graphics.Path
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.graphics.drawable.GradientDrawable
import android.widget.RadioGroup
import android.widget.RadioButton
import java.util.Calendar
import android.widget.ArrayAdapter
import android.widget.ListView
import android.text.InputType
import android.media.AudioFormat
import android.media.AudioTrack
import android.media.AudioManager
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import com.auramp.preview.GameplayNative
import com.auramp.preview.GameplayView

class GameplayActivity : Activity() {
    private var gameView: GameplayView? = null
    private var resumed = false
    private var game: GameplayNative? = null
    private var audioTrack: AudioTrack? = null
    private var sfxTrack: AudioTrack? = null
    @Volatile private var audioRunning = false
    private var audioAssetsLoaded = false
    private var networkHud: TextView? = null
    private var playerHud: TextView? = null
    private var healthBar: ProgressBar? = null
    private var armourBar: ProgressBar? = null
    private var textdrawLayer: FrameLayout? = null
    private val handler = Handler(Looper.getMainLooper())
    private val messages = ArrayDeque<String>()
    private var radar: MinimapView? = null
    private val refreshRadar = object : Runnable {
        override fun run() {
            val session = game ?: return
            try { session.minimapSnapshot()?.let { radar?.applySnapshot(it) } }
            catch (_: IllegalStateException) { return }
            if (resumed) handler.postDelayed(this, 500)
        }
    }
    private val refreshNetwork = object : Runnable {
        override fun run() {
            val session = game ?: return
            val hud = networkHud ?: return
            try {
                repeat(8) {
                    val line = session.takeSampChat()
                    if (line.isNotEmpty()) {
                        if (messages.size == 4) messages.removeFirst()
                        messages.addLast(line)
                    }
                }
                // Schedule completed 0.3DL resource installs without blocking UI input.
                session.requestResourceInstall(File(cacheDir, "aura-models").absolutePath)
                session.takeSampDialog()?.let { showSampDialog(session, it) }
                session.takeSampTextDraw()?.let { showSampTextDraw(session, it) }
                hud.text = (listOf(session.sampStatus()) + messages).joinToString("\n")
                playerHud?.text = "HP ${session.localHealth()}   ARM ${session.localArmour()}\n$${session.localMoney()}   ${Calendar.getInstance().get(Calendar.HOUR_OF_DAY).toString().padStart(2,'0')}:${Calendar.getInstance().get(Calendar.MINUTE).toString().padStart(2,'0')}"
                healthBar?.progress = session.localHealth().coerceIn(0, 100)
                armourBar?.progress = session.localArmour().coerceIn(0, 100)
                if (resumed) handler.postDelayed(this, 250)
            } catch (_: IllegalStateException) {
                hud.text = "Gameplay session ended"
            }
        }
    }
    private fun showSampTextDraw(session: GameplayNative, wire: ByteArray) {
        if (wire.size < 18) return
        val input = ByteBuffer.wrap(wire).order(ByteOrder.LITTLE_ENDIAN)
        val id = input.short.toInt() and 0xffff; input.get(); val selectable = input.get().toInt() != 0
        val x = input.float; val y = input.float; input.float; input.float; val colour = input.int
        val n = input.short.toInt() and 0xffff; if (n > input.remaining()) return
        val textBytes = ByteArray(n); input.get(textBytes)
        val layer = textdrawLayer ?: return
        val label = TextView(this).apply { text = String(textBytes, Charsets.UTF_8); setTextColor(colour or 0xff000000.toInt()); setBackgroundColor(0x66000000); setPadding(6, 2, 6, 2) }
        label.x = x * layer.width.coerceAtLeast(1); label.y = y * layer.height.coerceAtLeast(1)
        if (selectable) label.setOnClickListener { session.selectSampTextDraw(id, wire[2].toInt() != 0) }
        layer.addView(label, FrameLayout.LayoutParams(-2, -2))
        label.postDelayed({ layer.removeView(label) }, 10000)
    }
    private fun showSampDialog(session: GameplayNative, wire: ByteArray) {
        if (wire.size < 3) return
        val input = ByteBuffer.wrap(wire).order(ByteOrder.LITTLE_ENDIAN)
        val id = input.short.toInt(); val style = input.get().toInt() and 255
        fun field(): String {
            if (input.remaining() < 2) return ""
            val length = input.short.toInt() and 0xffff
            if (length > input.remaining()) { input.position(input.limit()); return "" }
            val data = ByteArray(length); input.get(data); return String(data, Charsets.UTF_8)
        }
        val title = field(); val first = field(); val second = field(); val body = field()
        val lines = body.split("\\n")
        val builder = AlertDialog.Builder(this).setTitle(title)
        val editor = EditText(this).apply { setText("") }
        val list = ListView(this)
        val tabular = style == 4 || style == 5
        if (style == 1 || style == 3) {
            editor.inputType = if (style == 3) InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD else InputType.TYPE_CLASS_TEXT
            editor.hint = body
            builder.setView(editor)
        } else if (style == 2 || tabular) {
            list.adapter = ArrayAdapter(this, android.R.layout.simple_list_item_single_choice, lines)
            list.choiceMode = ListView.CHOICE_MODE_SINGLE
            builder.setView(list)
        } else builder.setMessage(body)
        builder.setNegativeButton(second.ifEmpty { "Cancel" }) { _, _ -> session.sendSampDialogResponse(id, 0, -1, if (style == 1 || style == 3) editor.text.toString() else "") }
        builder.setPositiveButton(first.ifEmpty { "OK" }) { _, _ ->
            val selected = if (style == 2 || tabular) list.checkedItemPosition else -1
            val text = if (style == 1 || style == 3) editor.text.toString() else if (selected >= 0) lines[selected] else ""
            session.sendSampDialogResponse(id, 1, selected, text)
        }
        builder.show()
    }
    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()
    private fun immersiveGame() {
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        actionBar?.hide()
        if (Build.VERSION.SDK_INT >= 30) {
            window.setDecorFitsSystemWindows(false)
            window.insetsController?.hide(WindowInsets.Type.systemBars())
            window.insetsController?.systemBarsBehavior =
                WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        } else {
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility =
                View.SYSTEM_UI_FLAG_FULLSCREEN or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_LAYOUT_STABLE or
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
        }
    }
    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) immersiveGame()
    }
    private fun hudButton(label: String, action: () -> Unit): Button = Button(this).apply {
        text = label
        isAllCaps = false
        setTextColor(android.graphics.Color.WHITE)
        background = GradientDrawable().apply {
            setColor(0x9919232d.toInt()); cornerRadius = dp(8).toFloat()
            setStroke(dp(1),0x66ffffff)
        }
        minWidth = 0; minHeight = 0
        minimumWidth = 0; minimumHeight = dp(32)
        setPadding(dp(10),dp(5),dp(10),dp(5))
        setOnClickListener { action() }
    }
    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        immersiveGame()
        val host = intent.getStringExtra("host")
        val root = FrameLayout(this)
        val status = TextView(this).apply { text = "Loading gameplay assets…" }
        root.addView(status)
        setContentView(root)
        Thread {
            try {
                val game = if (intent.hasExtra("gameDir")) GameplayNative.fromGameDirectory(
                    requireNotNull(intent.getStringExtra("gameDir")),
                    intent.getDoubleExtra("x", 0.0), intent.getDoubleExtra("y", 0.0),
                    intent.getDoubleExtra("z", 0.0), intent.getIntExtra("interior", 0), host != null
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
                        game.setGraphicsQuality(prefs.getInt("graphics_quality", 1).coerceIn(0, 2))
                        val view = GameplayView(this, game)
                        view.loadOriginalControls(intent.getStringExtra("gameDir"))
                        view.setNetworkActionsEnabled(host != null)
                        view.setVehicleControlEnabled(host != null ||
                            intent.getStringExtra("vehicleDff") != null || game.starterVehicleAvailable())
                        view.setSteeringMode(prefs.getInt("steering_mode", GameplayView.STEERING_ANALOG))
                        gameView = view
                        this.game = game
                        startRadioAudio(game, intent.getStringExtra("gameDir"))
                        startSfxAudio(game)
                        root.removeAllViews()
                        root.addView(view, FrameLayout.LayoutParams(-1, -1))
                        textdrawLayer = FrameLayout(this).also { root.addView(it, FrameLayout.LayoutParams(-1, -1)) }
                        val hud = TextView(this).apply {
                            setTextColor(android.graphics.Color.WHITE); setBackgroundColor(0x99000000.toInt());
                            setPadding(12, 8, 12, 8); text = "HP 100   ARM 0\n$0   00:00"
                        }
                        playerHud = hud
                        root.addView(hud, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.END).apply { topMargin = dp(40); rightMargin = dp(6) })
                        healthBar = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply { max = 100; progress = game.localHealth() }
                        armourBar = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply { max = 100; progress = game.localArmour() }
                        root.addView(healthBar, FrameLayout.LayoutParams(dp(132), dp(8), Gravity.TOP or Gravity.END).apply { topMargin = dp(76); rightMargin = dp(6) })
                        root.addView(armourBar, FrameLayout.LayoutParams(dp(132), dp(8), Gravity.TOP or Gravity.END).apply { topMargin = dp(88); rightMargin = dp(6) })
                        // Keep the status radar away from run/brake/jump touch targets.
                        // Size in dp so it does not dominate high-density screens.
                        val density = resources.displayMetrics.density
                        val map = MinimapView(this, view.originalControlIcon("arrow_hud"), view.originalControlIcon("radar_north")).also { radar = it }
                        root.addView(map, FrameLayout.LayoutParams(
                            (100 * density).toInt(), (100 * density).toInt(),
                            Gravity.TOP or Gravity.START
                        ).apply {
                            topMargin = (56 * density).toInt()
                            leftMargin = (6 * density).toInt()
                        })
                        root.addView(hudButton("× Exit") { finish() },
                            FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.END).apply { rightMargin = dp(6); topMargin = dp(4) })
                        root.addView(hudButton("⚙ Controls") {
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
                                panel.addView(TextView(this@GameplayActivity).apply { text = "Driving controls" })
                                val steering = RadioGroup(this@GameplayActivity).apply {
                                    orientation = RadioGroup.VERTICAL
                                }
                                val choices = listOf("Analog joystick", "Left/right arrows", "Steering wheel")
                                val steeringIds = choices.map { title ->
                                    val radio = RadioButton(this@GameplayActivity).apply {
                                        id = View.generateViewId()
                                        text = title
                                    }
                                    steering.addView(radio)
                                    radio.id
                                }
                                steering.check(steeringIds[prefs.getInt("steering_mode", 0).coerceIn(0, 2)])
                                panel.addView(steering)
                                AlertDialog.Builder(this@GameplayActivity).setTitle("Control settings")
                                    .setView(panel).setNegativeButton("Cancel", null)
                                    .setPositiveButton("Save") { _, _ ->
                                        val d = dead.progress / 100f
                                        val s = (sensitivity.progress + 10) / 100f
                                        try {
                                            game.setInputSettings(d.toDouble(), s.toDouble())
                                            val mode = steeringIds.indexOf(steering.checkedRadioButtonId).coerceAtLeast(0)
                                            view.setSteeringMode(mode)
                                            prefs.edit().putFloat("deadzone", d).putFloat("sensitivity", s)
                                                .putInt("steering_mode", mode).apply()
                                        } catch (e: RuntimeException) {
                                            android.widget.Toast.makeText(this@GameplayActivity, "Controls unavailable", android.widget.Toast.LENGTH_SHORT).show()
                                        }
                                    }.show()
                        }, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START).apply {
                            topMargin = dp(4); leftMargin = dp(4)
                        })
                        root.addView(hudButton("Graphics") {
                            val labels = arrayOf("Low (less scenery)", "Balanced (standard)", "High (more scenery, more memory)")
                            var quality = prefs.getInt("graphics_quality", 1).coerceIn(0, 2)
                            AlertDialog.Builder(this@GameplayActivity).setTitle("World detail")
                                .setSingleChoiceItems(labels, quality) { _, which -> quality = which }
                                .setNegativeButton("Cancel", null)
                                .setPositiveButton("Apply") { _, _ ->
                                    try {
                                        game.setGraphicsQuality(quality)
                                        prefs.edit().putInt("graphics_quality", quality).apply()
                                    } catch (_: RuntimeException) {
                                        android.widget.Toast.makeText(this@GameplayActivity, "Graphics setting unavailable", android.widget.Toast.LENGTH_SHORT).show()
                                    }
                                }.show()
                        }, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START).apply {
                            topMargin = dp(4); leftMargin = dp(104)
                        })
                        if (host != null) {
                            val port = intent.getIntExtra("port", 7777)
                            val nickname = requireNotNull(intent.getStringExtra("nickname"))
                            attachMultiplayer(root, game, host, port, nickname)
                        }
                        if (resumed) handler.post(refreshRadar) else view.onPause()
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
    private class MinimapView(context: android.content.Context, private val arrowArt: Bitmap?, private val northArt: Bitmap?) : View(context) {
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        private val clip = Path()
        private var wire = doubleArrayOf(0.0, 0.0, 0.0)
        fun applySnapshot(value: DoubleArray) {
            if(value.size < 3 || value.any { !it.isFinite() }) return
            val roads=value[1].toInt(); val markers=value[2].toInt()
            if(roads !in 0..256 || markers !in 0..32 || value.size != 3+4*(roads+markers)) return
            wire=value; invalidate()
        }
        override fun onDraw(canvas: Canvas) {
            super.onDraw(canvas)
            val cx=width/2f; val cy=height/2f; val radius=width.coerceAtMost(height)/2f-2f
            if(radius <= 0) return
            paint.style=Paint.Style.FILL;paint.color=0xbb151c24.toInt()
            canvas.drawCircle(cx,cy,radius,paint)
            clip.reset();clip.addCircle(cx,cy,radius,Path.Direction.CW)
            canvas.save();canvas.clipPath(clip)
            val scale=radius/180f
            val roads=wire[1].toInt();val markers=wire[2].toInt()
            paint.color=0xccb9bec2.toInt();paint.strokeWidth=2f
            var i=3
            repeat(roads) {
                canvas.drawLine(cx+wire[i].toFloat()*scale,cy-wire[i+1].toFloat()*scale,
                    cx+wire[i+2].toFloat()*scale,cy-wire[i+3].toFloat()*scale,paint)
                i+=4
            }
            repeat(markers) {
                val rgba=wire[i+2].toLong()
                paint.color=((rgba and 255L) shl 24 or ((rgba ushr 8) and 0xffffffL)).toInt()
                val x=cx+wire[i].toFloat()*scale;val y=cy-wire[i+1].toFloat()*scale
                if(wire[i+3].toInt()==1)canvas.drawRect(x-2.5f,y-2.5f,x+2.5f,y+2.5f,paint)
                else canvas.drawCircle(x,y,2.5f,paint)
                i+=4
            }
            canvas.save();canvas.translate(cx,cy)
            canvas.rotate((-Math.toDegrees(wire[0])).toFloat())
            paint.color=android.graphics.Color.WHITE
            if (arrowArt != null && !arrowArt.isRecycled) {
                canvas.rotate(90f)
                paint.isFilterBitmap=true
                canvas.drawBitmap(arrowArt,null,RectF(-9f,-9f,9f,9f),paint)
            } else {
                val arrow=Path().apply { moveTo(7f,0f);lineTo(-4f,-5f);lineTo(-2f,0f);lineTo(-4f,5f);close() }
                canvas.drawPath(arrow,paint)
            }
            canvas.restore()
            if (northArt != null && !northArt.isRecycled) {
                val y=cy-radius+7f
                canvas.drawBitmap(northArt,null,RectF(cx-7f,y-7f,cx+7f,y+7f),paint)
            }
            canvas.restore()
            paint.style=Paint.Style.STROKE;paint.strokeWidth=2f;paint.color=0xffc7c9c9.toInt()
            canvas.drawCircle(cx,cy,radius,paint)
            paint.style=Paint.Style.FILL
        }
    }
    private fun attachMultiplayer(root: FrameLayout, game: GameplayNative, host: String, port: Int, nickname: String) {
        val panel = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        val hud = TextView(this).apply {
            setTextColor(android.graphics.Color.WHITE)
            setBackgroundColor(0x99000000.toInt())
            maxLines = 5
            text = "Connecting to $host:$port…"
        }
        networkHud = hud
        panel.addView(hud)
        val actions = LinearLayout(this)
        val connect = {
            messages.clear()
            if (!game.connectSamp(host, port, nickname, 0))
                toast("The previous connection attempt is still ending.")
        }
        actions.addView(hudButton("Session") {
                AlertDialog.Builder(this@GameplayActivity).setTitle("$host:$port")
                    .setItems(arrayOf("Reconnect", "Disconnect")) { _, choice ->
                        try {
                            if (choice == 0) connect() else {
                                game.disconnectSamp()
                                messages.clear()
                            }
                        } catch (_: IllegalStateException) { toast("Gameplay session ended.") }
                    }.show()
        })
        actions.addView(hudButton("Chat") {
                val message = EditText(this@GameplayActivity).apply { isSingleLine = true }
                AlertDialog.Builder(this@GameplayActivity).setTitle("Chat message")
                    .setView(message).setNegativeButton("Cancel", null)
                    .setPositiveButton("Send") { _, _ ->
                        try {
                            if (!game.sendSampChat(message.text.toString().trim()))
                                toast("Join the game and enter a message up to 128 bytes.")
                        } catch (_: IllegalStateException) { toast("Gameplay session ended.") }
                    }.show()
        })
        panel.addView(actions)
        root.addView(panel, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.CENTER_HORIZONTAL))
        connect()
        if (resumed) handler.post(refreshNetwork)
    }

    private fun toast(message: String) =
        android.widget.Toast.makeText(this, message, android.widget.Toast.LENGTH_SHORT).show()

    private fun startRadioAudio(session: GameplayNative, directory: String?) {
        audioAssetsLoaded = directory != null && session.loadAudio("$directory/audio")
        if (!audioAssetsLoaded || !session.openRadioTrack(0)) return
        val rate = session.radioRate(); val channels = session.radioChannels()
        if (rate <= 0 || channels !in 1..2) return
        val mask = if (channels == 1) AudioFormat.CHANNEL_OUT_MONO else AudioFormat.CHANNEL_OUT_STEREO
        val min = AudioTrack.getMinBufferSize(rate, mask, AudioFormat.ENCODING_PCM_16BIT)
        if (min <= 0) return
        val track = AudioTrack(AudioManager.STREAM_MUSIC, rate, mask, AudioFormat.ENCODING_PCM_16BIT, min * 2, AudioTrack.MODE_STREAM)
        audioTrack = track; audioRunning = true; track.play()
        Thread {
            while (audioRunning && !isFinishing) {
                val frames = session.readRadioFrames(min.coerceAtMost(4096)) ?: break
                if (frames.isEmpty()) break
                track.write(frames, 0, frames.size)
            }
            runOnUiThread { try { track.stop() } catch (_: IllegalStateException) {} ; track.release(); if (audioTrack === track) audioTrack = null }
        }.start()
    }

    /** Streams the shared native mixer (vehicle/environment SFX) to AudioTrack. */
    private fun startSfxAudio(session: GameplayNative) {
        if (!audioAssetsLoaded || sfxTrack != null) return
        val rate = 22050
        val mask = AudioFormat.CHANNEL_OUT_MONO
        val min = AudioTrack.getMinBufferSize(rate, mask, AudioFormat.ENCODING_PCM_16BIT)
        if (min <= 0) return
        val track = AudioTrack(AudioManager.STREAM_MUSIC, rate, mask, AudioFormat.ENCODING_PCM_16BIT,
            min * 2, AudioTrack.MODE_STREAM)
        sfxTrack = track; audioRunning = true; track.play()
        Thread {
            while (audioRunning && !isFinishing) {
                val frames = session.readMixedFrames((min / 2).coerceAtMost(4096)) ?: break
                if (frames.isEmpty()) break
                track.write(frames, 0, frames.size)
            }
            runOnUiThread { try { track.stop() } catch (_: IllegalStateException) {} ; track.release(); if (sfxTrack === track) sfxTrack = null }
        }.start()
    }

    override fun onResume() {
        super.onResume()
        resumed = true
        gameView?.onResume()
        if (networkHud != null) handler.post(refreshNetwork)
        if (radar != null) handler.post(refreshRadar)
    }

    override fun onPause() {
        resumed = false
        handler.removeCallbacks(refreshNetwork)
        handler.removeCallbacks(refreshRadar)
        gameView?.onPause()
        super.onPause()
    }

    override fun onDestroy() {
        audioRunning = false
        audioTrack?.let { try { it.stop() } catch (_: IllegalStateException) {} ; it.release() }
        audioTrack = null
        sfxTrack?.let { try { it.stop() } catch (_: IllegalStateException) {} ; it.release() }
        sfxTrack = null
        handler.removeCallbacks(refreshNetwork)
        handler.removeCallbacks(refreshRadar)
        gameView?.close()
        textdrawLayer = null
        radar = null
        gameView = null
        game = null
        super.onDestroy()
    }
}
