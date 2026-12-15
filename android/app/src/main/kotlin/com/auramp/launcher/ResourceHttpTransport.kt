package com.auramp.launcher

import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicLong

/** Host adapter for the shared async resource transport; never runs on GL/RakNet threads. */
class ResourceHttpTransport {
    data class Result(val ok: Boolean, val path: String = "", val size: Long = 0)
    private val pool = Executors.newCachedThreadPool()
    private val jobs = ConcurrentHashMap<Long, HttpURLConnection>()
    private val ids = AtomicLong(1)
    fun fetch(url: String, destination: File, maxBytes: Long = 64L * 1024 * 1024,
              timeoutMs: Int = 10000, done: (Result) -> Unit): Long {
        val id = ids.getAndIncrement()
        pool.execute {
            var connection: HttpURLConnection? = null
            try {
                connection = URL(url).openConnection() as HttpURLConnection
                connection.connectTimeout = timeoutMs; connection.readTimeout = timeoutMs
                jobs[id] = connection; connection.connect()
                if (connection.responseCode !in 200..299) throw IllegalStateException("HTTP ${connection.responseCode}")
                var total = 0L; destination.parentFile?.mkdirs()
                connection.inputStream.use { input -> destination.outputStream().use { output ->
                    val buffer = ByteArray(64 * 1024)
                    while (true) { val count=input.read(buffer); if (count<0) break; total+=count; if(total>maxBytes) throw IllegalStateException("resource too large"); output.write(buffer,0,count) }
                }}
                done(Result(true, destination.absolutePath, total))
            } catch (_: Exception) { destination.delete(); done(Result(false)) }
            finally { jobs.remove(id); connection?.disconnect() }
        }
        return id
    }
    fun cancel(id: Long) { jobs.remove(id)?.disconnect() }
}
