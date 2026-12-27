package com.ghosttracker.app.net

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.net.wifi.WifiNetworkSpecifier
import android.os.Build
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import java.io.BufferedInputStream
import java.io.BufferedOutputStream
import java.io.File
import java.io.FileOutputStream
import java.io.InputStream
import java.net.InetSocketAddress
import java.net.Socket

data class PcapFrame(val len: Int, val type: String, val src: String)

/**
 * Se une al AP del firmware (GhostTracker-PCAP), abre TCP 192.168.4.1:4444,
 * lee el stream pcap (LINKTYPE 802.11), lo escribe a un archivo y publica stats en vivo.
 */
class PcapClient(private val ctx: Context) {

    companion object {
        const val AP_SSID = "GhostTracker-PCAP"
        const val AP_PASS = "ghostcap1234"
        const val HOST = "192.168.4.1"
        const val PORT = 4444
        private const val RECENT_MAX = 40
    }

    private val _running = MutableStateFlow(false);   val running: StateFlow<Boolean> = _running.asStateFlow()
    private val _status  = MutableStateFlow("inactivo"); val status: StateFlow<String> = _status.asStateFlow()
    private val _packets = MutableStateFlow(0L);       val packets: StateFlow<Long> = _packets.asStateFlow()
    private val _bytes   = MutableStateFlow(0L);       val bytes: StateFlow<Long> = _bytes.asStateFlow()
    private val _pps     = MutableStateFlow(0);        val pps: StateFlow<Int> = _pps.asStateFlow()
    private val _elapsed = MutableStateFlow(0L);       val elapsed: StateFlow<Long> = _elapsed.asStateFlow()
    private val _recent  = MutableStateFlow<List<PcapFrame>>(emptyList()); val recent: StateFlow<List<PcapFrame>> = _recent.asStateFlow()
    private val _eapol   = MutableStateFlow(0L);        val eapol: StateFlow<Long> = _eapol.asStateFlow()
    // BSSIDs con material de handshake capturado (bssid -> nº de EAPOL)
    private val hsMap = LinkedHashMap<String, Int>()
    private val _handshakeAps = MutableStateFlow<List<Pair<String, Int>>>(emptyList())
    val handshakeAps: StateFlow<List<Pair<String, Int>>> = _handshakeAps.asStateFlow()

    private val cm = ctx.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
    private var cb: ConnectivityManager.NetworkCallback? = null
    @Volatile private var socket: Socket? = null
    @Volatile private var reader: Thread? = null
    @Volatile private var alive = false
    var file: File? = null; private set

    fun start() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            _status.value = "Requiere Android 10+. Unite manualmente al WiFi $AP_SSID."
            return
        }
        if (_running.value) return
        _running.value = true
        _packets.value = 0; _bytes.value = 0; _pps.value = 0; _elapsed.value = 0
        _recent.value = emptyList(); _eapol.value = 0; hsMap.clear(); _handshakeAps.value = emptyList()
        _status.value = "Uniéndose a $AP_SSID…"

        val spec = WifiNetworkSpecifier.Builder()
            .setSsid(AP_SSID).setWpa2Passphrase(AP_PASS).build()
        val req = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .setNetworkSpecifier(spec).build()

        cb = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                _status.value = "WiFi OK, conectando a $HOST:$PORT…"
                startReader(network)
            }
            override fun onUnavailable() {
                _status.value = "No se pudo unir al AP (¿iniciaste pcap en la placa?)"
                stop()
            }
            override fun onLost(network: Network) {
                if (alive) _status.value = "AP perdido"
            }
        }
        try {
            cm.requestNetwork(req, cb as ConnectivityManager.NetworkCallback, 30_000)
        } catch (e: Exception) {
            _status.value = "Error solicitando WiFi: ${e.message}"; stop()
        }
    }

    private fun startReader(network: Network) {
        if (alive) return
        alive = true
        reader = Thread {
            try {
                val f = File(ctx.cacheDir, "ghosttracker_live.pcap")
                file = f
                val out = BufferedOutputStream(FileOutputStream(f))
                val s = network.socketFactory.createSocket()
                s.connect(InetSocketAddress(HOST, PORT), 8000)
                s.tcpNoDelay = true
                socket = s
                val ins = BufferedInputStream(s.getInputStream())
                _status.value = "Capturando ✓"

                // Global header (24 B)
                val gh = ByteArray(24)
                if (!readFully(ins, gh, 24)) { _status.value = "Sin datos"; return@Thread }
                out.write(gh, 0, 24)
                val magicOk = gh[0] == 0xd4.toByte() && gh[1] == 0xc3.toByte()
                if (!magicOk) _status.value = "Header pcap inesperado (sigo igual)"

                val rec = ByteArray(16)
                val payload = ByteArray(2048)
                var pkts = 0L; var bytes = 24L; var eapolN = 0L
                var lastUi = System.currentTimeMillis()
                val t0 = lastUi
                var secWindow = lastUi; var secCount = 0
                val recentBuf = ArrayList<PcapFrame>(RECENT_MAX)

                while (alive) {
                    if (!readFully(ins, rec, 16)) break
                    out.write(rec, 0, 16)
                    val inclLen = le32(rec, 8)
                    if (inclLen <= 0 || inclLen > payload.size) break
                    if (!readFully(ins, payload, inclLen)) break
                    out.write(payload, 0, inclLen)

                    pkts++; bytes += 16 + inclLen; secCount++
                    val fr = classify(payload, inclLen)
                    recentBuf.add(0, fr); if (recentBuf.size > RECENT_MAX) recentBuf.removeAt(recentBuf.size - 1)
                    if (fr.type.startsWith("EAPOL")) {
                        eapolN++
                        val bssid = if (inclLen >= 22) mac(payload, 16) else fr.src   // addr3 ~ BSSID
                        hsMap[bssid] = (hsMap[bssid] ?: 0) + 1
                    }

                    val now = System.currentTimeMillis()
                    if (now - secWindow >= 1000) { _pps.value = secCount; secCount = 0; secWindow = now }
                    if (now - lastUi >= 200) {
                        _packets.value = pkts; _bytes.value = bytes; _eapol.value = eapolN
                        _elapsed.value = (now - t0) / 1000
                        _recent.value = ArrayList(recentBuf)
                        _handshakeAps.value = hsMap.entries.map { it.key to it.value }
                        lastUi = now
                    }
                }
                out.flush(); out.close()
                _packets.value = pkts; _bytes.value = bytes
                if (alive) _status.value = "Stream cerrado por la placa"
            } catch (e: Exception) {
                if (alive) _status.value = "Error: ${e.message}"
            } finally {
                try { socket?.close() } catch (_: Exception) {}
            }
        }.also { it.isDaemon = true; it.start() }
    }

    fun stop() {
        alive = false; _running.value = false
        try { socket?.close() } catch (_: Exception) {}
        socket = null
        cb?.let { try { cm.unregisterNetworkCallback(it) } catch (_: Exception) {} }
        cb = null
        if (_status.value.startsWith("Capturando")) _status.value = "Detenido"
    }

    private fun readFully(ins: InputStream, buf: ByteArray, len: Int): Boolean {
        var off = 0
        while (off < len) {
            val r = ins.read(buf, off, len - off)
            if (r < 0) return false
            off += r
        }
        return true
    }

    private fun le32(b: ByteArray, o: Int): Int =
        (b[o].toInt() and 0xff) or ((b[o + 1].toInt() and 0xff) shl 8) or
        ((b[o + 2].toInt() and 0xff) shl 16) or ((b[o + 3].toInt() and 0xff) shl 24)

    /** Clasifica un frame 802.11 por su Frame Control. */
    private fun classify(p: ByteArray, len: Int): PcapFrame {
        if (len < 2) return PcapFrame(len, "¿?", "")
        val fc = p[0].toInt() and 0xff
        val type = (fc shr 2) and 0x3
        val sub = (fc shr 4) and 0xf
        val label = when (type) {
            0 -> when (sub) {   // management
                8 -> "Beacon"; 4 -> "ProbeReq"; 5 -> "ProbeResp"; 0 -> "AssocReq"
                1 -> "AssocResp"; 11 -> "Auth"; 12 -> "Deauth"; 10 -> "Disassoc"
                else -> "Mgmt/$sub"
            }
            1 -> when (sub) {   // control
                11 -> "RTS"; 12 -> "CTS"; 13 -> "ACK"; 9 -> "BlockAck"; else -> "Ctrl/$sub"
            }
            2 -> if (isEapol(p, len)) "EAPOL 🔑" else if (sub and 0x8 != 0) "QoS Data" else "Data"
            else -> "Ext/$sub"
        }
        // addr2 (transmisor) en bytes 10..15 para la mayoría de los frames
        val src = if (len >= 16) mac(p, 10) else ""
        return PcapFrame(len, label, src)
    }

    private fun mac(p: ByteArray, o: Int): String =
        (0 until 6).joinToString(":") { "%02X".format(p[o + it].toInt() and 0xff) }

    /** Busca la firma SNAP de EAPOL (AA AA 03 00 00 00 88 8E). */
    private fun isEapol(p: ByteArray, len: Int): Boolean {
        val lim = minOf(len - 8, 60)
        var i = 24
        while (i <= lim) {
            if (p[i].toInt() and 0xff == 0xAA && p[i+1].toInt() and 0xff == 0xAA &&
                p[i+2].toInt() == 0x03 && p[i+3].toInt() == 0x00 && p[i+4].toInt() == 0x00 &&
                p[i+5].toInt() == 0x00 && p[i+6].toInt() and 0xff == 0x88 && p[i+7].toInt() and 0xff == 0x8E)
                return true
            i++
        }
        return false
    }
}
