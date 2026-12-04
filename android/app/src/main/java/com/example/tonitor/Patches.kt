// Patches.kt
// Saved patches, as files in the app's own storage:
//   patches/strip/NAME.tsp   one strip's sounds and settings (TonitorBridge.stripPatchSave)
//   patches/setup/NAME.tns   everything: the eight strips, the master effects and volume, and the EQ
// The calls that touch the synth run on the control thread (Engine.post); the file calls are small and run where called.
package com.example.tonitor

import android.content.Context
import java.io.File

object Patches {
    enum class Kind(val dir: String, val ext: String) { STRIP("strip", "tsp"), SETUP("setup", "tns") }

    // A patch in the list: its name, and for a strip patch the engine it plays.
    data class Entry(val name: String, val engine: Int?)

    private fun dir(context: Context, kind: Kind): File =
        File(context.applicationContext.filesDir, "patches/${kind.dir}").apply { mkdirs() }

    private fun file(context: Context, kind: Kind, name: String) = File(dir(context, kind), "$name.${kind.ext}")

    // A name as it can be kept: letters, digits, spaces and - _ . ( ) + #, at most 40 characters.
    fun clean(name: String): String =
        name.trim().map { c -> if (c.isLetterOrDigit() || c in " -_.()+#") c else '-' }.joinToString("").take(40).trim()

    fun exists(context: Context, kind: Kind, name: String) = file(context, kind, name).exists()

    fun list(context: Context, kind: Kind): List<Entry> =
        (dir(context, kind).listFiles() ?: emptyArray())
            .filter { it.isFile && it.extension == kind.ext }
            .map { f -> Entry(f.nameWithoutExtension, if (kind == Kind.STRIP) stripEngine(f) else null) }
            .sortedBy { it.name.lowercase() }

    // The engine byte of a strip patch (tn_patch_t: magic, size, engines + 3, then the strip record: engine first).
    private fun stripEngine(f: File): Int? {
        val e = try {
            f.inputStream().use { s ->
                val head = ByteArray(13)
                if (s.read(head) == 13) head[12].toInt() and 0xFF else null
            }
        } catch (x: Exception) {
            null
        }
        return e?.takeIf { it < TonitorBridge.ENGINES }
    }

    fun delete(context: Context, kind: Kind, name: String) = file(context, kind, name).delete()

    fun rename(context: Context, kind: Kind, from: String, to: String): Boolean {
        val dst = file(context, kind, to)
        return !dst.exists() && file(context, kind, from).renameTo(dst)
    }

    private fun write(f: File, data: ByteArray) {
        val tmp = File(f.parentFile, f.name + ".tmp")
        tmp.writeBytes(data)
        if (!tmp.renameTo(f)) {
            f.delete()
            tmp.renameTo(f)
        }
    }

    // Saves strip i; done(true) on the UI thread when written.
    fun saveStrip(context: Context, strip: Int, name: String, done: (Boolean) -> Unit) {
        val f = file(context, Kind.STRIP, name)
        Engine.post({
            val data = TonitorBridge.stripPatchSave(strip)
            if (data != null) write(f, data)
            data != null
        }, done)
    }

    // Loads a strip patch onto strip i (which keeps its MIDI channel and mute).
    fun loadStrip(context: Context, strip: Int, name: String, done: (Boolean) -> Unit) {
        val f = file(context, Kind.STRIP, name)
        Engine.post({ f.exists() && TonitorBridge.stripPatchLoad(strip, f.readBytes()) }, done)
    }

    // A setup: the EQ's eight gains (one byte each, half decibels), then the synth's whole state.
    fun saveSetup(context: Context, name: String, done: (Boolean) -> Unit) {
        val f = file(context, Kind.SETUP, name)
        val eq = ByteArray(TonitorBridge.EQ_BANDS) { Eq.gains[it].toByte() }
        Engine.post({
            val state = TonitorBridge.saveState()
            if (state != null) write(f, eq + state)
            state != null
        }, done)
    }

    fun loadSetup(context: Context, name: String, done: (Boolean) -> Unit) {
        val f = file(context, Kind.SETUP, name)
        val app = context.applicationContext
        Engine.post({
            if (!f.exists()) return@post false
            val data = f.readBytes()
            val n = TonitorBridge.EQ_BANDS
            if (data.size <= n || !TonitorBridge.loadState(data.copyOfRange(n, data.size))) return@post false
            for (b in 0 until n) Eq.set(app, b, data[b].toInt().coerceIn(-24, 24))
            true
        }, done)
    }
}
