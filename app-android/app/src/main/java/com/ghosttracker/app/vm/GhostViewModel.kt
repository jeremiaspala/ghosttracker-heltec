package com.ghosttracker.app.vm

import android.app.Application
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.ghosttracker.app.ble.BleManager
import com.ghosttracker.app.ble.ConnectionState
import com.ghosttracker.app.net.PcapClient
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

data class ApRow(
    val idx: String,
    val ssid: String,
    val ch: String,
    val rssi: String,
    val enc: String,
    val bssid: String
)

data class BleRow(
    val idx: String,
    val name: String,
    val rssi: String,
    val addr: String
)

data class KarmaRow(
    val ssid: String,
    val mac: String
)

data class WardriveRow(
    val ssid: String,
    val bssid: String,
    val ch: String,
    val rssi: String,
    val lat: String,
    val lon: String,
    val utc: String
) {
    val hasFix: Boolean
        get() = lat.isNotBlank() && lon.isNotBlank() &&
                lat != "0" && lon != "0" && lat != "0.0" && lon != "0.0"
}

class GhostViewModel(app: Application) : AndroidViewModel(app) {

    val ble = BleManager(app)
    val pcap = PcapClient(app)

    val connectionState: StateFlow<ConnectionState> = ble.connectionState
    val deviceName: StateFlow<String?> = ble.deviceName

    private val _console = MutableStateFlow<List<String>>(emptyList())
    val console: StateFlow<List<String>> = _console.asStateFlow()

    private val _apList = MutableStateFlow<List<ApRow>>(emptyList())
    val apList: StateFlow<List<ApRow>> = _apList.asStateFlow()

    private val _bleList = MutableStateFlow<List<BleRow>>(emptyList())
    val bleList: StateFlow<List<BleRow>> = _bleList.asStateFlow()

    private val _loraSniffing = MutableStateFlow(false)
    val loraSniffing: StateFlow<Boolean> = _loraSniffing.asStateFlow()

    private val _wardriving = MutableStateFlow(false)
    val wardriving: StateFlow<Boolean> = _wardriving.asStateFlow()

    // Wardriving: acumulado de APs con GPS, deduplicado por BSSID.
    private val wardriveMap = LinkedHashMap<String, WardriveRow>()
    private val _wardriveList = MutableStateFlow<List<WardriveRow>>(emptyList())
    val wardriveList: StateFlow<List<WardriveRow>> = _wardriveList.asStateFlow()

    private val _deauthRunning = MutableStateFlow(false)
    val deauthRunning: StateFlow<Boolean> = _deauthRunning.asStateFlow()

    private val _beaconRunning = MutableStateFlow(false)
    val beaconRunning: StateFlow<Boolean> = _beaconRunning.asStateFlow()

    private val _sniffRunning = MutableStateFlow(false)
    val sniffRunning: StateFlow<Boolean> = _sniffRunning.asStateFlow()

    private val _karmaRunning = MutableStateFlow(false)
    val karmaRunning: StateFlow<Boolean> = _karmaRunning.asStateFlow()

    // Karma/PineAP: SSIDs cosechados de probe requests, deduplicados por SSID.
    private val karmaMap = LinkedHashMap<String, KarmaRow>()
    private val _karmaList = MutableStateFlow<List<KarmaRow>>(emptyList())
    val karmaList: StateFlow<List<KarmaRow>> = _karmaList.asStateFlow()

    private val _pcapRunning = MutableStateFlow(false)
    val pcapRunning: StateFlow<Boolean> = _pcapRunning.asStateFlow()

    private val _portalRunning = MutableStateFlow(false)
    val portalRunning: StateFlow<Boolean> = _portalRunning.asStateFlow()

    private val _floodRunning = MutableStateFlow(false)
    val floodRunning: StateFlow<Boolean> = _floodRunning.asStateFlow()

    private val _meshRunning = MutableStateFlow(false)
    val meshRunning: StateFlow<Boolean> = _meshRunning.asStateFlow()

    init {
        viewModelScope.launch {
            ble.lines.collect { line ->
                appendConsole(line)
                parseLine(line)
            }
        }
    }

    private fun appendConsole(line: String) {
        _console.value = (_console.value + line).takeLast(MAX_CONSOLE_LINES)
    }

    fun localLog(line: String) = appendConsole(line)

    private fun parseLine(line: String) {
        when {
            line.startsWith("AP|") -> {
                val p = line.split("|")
                if (p.size >= 7) {
                    _apList.value = _apList.value + ApRow(p[1], p[2], p[3], p[4], p[5], p[6])
                }
            }
            line.startsWith("BLE|") -> {
                val p = line.split("|")
                if (p.size >= 5) {
                    _bleList.value = _bleList.value + BleRow(p[1], p[2], p[3], p[4])
                }
            }
            line.startsWith("TRACK|") -> {
                val p = line.split("|")
                if (p.size >= 4) {
                    _bleList.value = _bleList.value + BleRow("!", "⚠ ${p[1]}", p[2], p[3])
                }
            }
            line.startsWith("KARMA+|") || line.startsWith("KARMA|") -> {
                // KARMA+|mac|ssid (live) · KARMA|mac|ssid (desde wifi.karma.list)
                val p = line.split("|")
                if (p.size >= 3 && p[2].isNotBlank()) {
                    val row = KarmaRow(ssid = p[2], mac = p[1])
                    karmaMap[row.ssid] = row
                    _karmaList.value = karmaMap.values.toList()
                }
            }
            line.startsWith("WARDRIVE|") -> {
                // WARDRIVE|ssid|bssid|ch|rssi|lat|lon|utc
                val p = line.split("|")
                if (p.size >= 8 && p[2].isNotBlank()) {
                    val row = WardriveRow(p[1], p[2], p[3], p[4], p[5], p[6], p[7])
                    val prev = wardriveMap[row.bssid]
                    // Guardar/actualizar: preferir fila con fix GPS y mejor RSSI.
                    val keep = when {
                        prev == null -> row
                        row.hasFix && !prev.hasFix -> row
                        row.hasFix == prev.hasFix &&
                            (row.rssi.toIntOrNull() ?: -999) > (prev.rssi.toIntOrNull() ?: -999) -> row
                        else -> prev
                    }
                    wardriveMap[row.bssid] = keep
                    _wardriveList.value = wardriveMap.values.toList()
                }
            }
        }
    }

    fun clearWardrive() {
        wardriveMap.clear()
        _wardriveList.value = emptyList()
    }

    /** KML con un Placemark por AP que tenga fix GPS. */
    fun buildKml(): String {
        val sb = StringBuilder()
        sb.append("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n")
        sb.append("<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Document>\n")
        sb.append("<name>GhostTracker wardrive</name>\n")
        for (r in wardriveMap.values) {
            if (!r.hasFix) continue
            val name = xmlEsc(r.ssid.ifBlank { "(oculto)" })
            sb.append("<Placemark><name>").append(name).append("</name>\n")
            sb.append("<description>BSSID: ").append(xmlEsc(r.bssid))
                .append(" | ch ").append(xmlEsc(r.ch))
                .append(" | ").append(xmlEsc(r.rssi)).append(" dBm | ")
                .append(xmlEsc(r.utc)).append("</description>\n")
            sb.append("<Point><coordinates>")
                .append(r.lon).append(",").append(r.lat).append(",0")
                .append("</coordinates></Point></Placemark>\n")
        }
        sb.append("</Document></kml>\n")
        return sb.toString()
    }

    /** CSV formato WiGLE (importable en wigle.net / apps de wardriving). */
    fun buildWigleCsv(): String {
        val sb = StringBuilder()
        sb.append("WigleWifi-1.4,appRelease=GhostTracker,model=HeltecWT,release=1,device=ESP32S3,display=,board=,brand=\n")
        sb.append("MAC,SSID,AuthMode,FirstSeen,Channel,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,Type\n")
        for (r in wardriveMap.values) {
            if (!r.hasFix) continue
            sb.append(r.bssid).append(",")
                .append("\"").append(r.ssid.replace("\"", "'")).append("\",")
                .append("[OPEN],")
                .append(r.utc).append(",")
                .append(r.ch).append(",")
                .append(r.rssi).append(",")
                .append(r.lat).append(",").append(r.lon).append(",")
                .append("0,10,WIFI\n")
        }
        return sb.toString()
    }

    private fun xmlEsc(s: String): String = s
        .replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        .replace("\"", "&quot;")

    // ------------------------------------------------------------- pcap live
    /** Inicia pcap en la placa (BLE) y, tras levantar el AP, abre la captura en el teléfono. */
    fun startPcap(ch: Int) {
        sendCommand("wifi.pcap.start $ch")
        viewModelScope.launch {
            delay(1800)   // dar tiempo a que el softAP del firmware esté arriba
            pcap.start()
        }
    }

    fun stopPcap() {
        pcap.stop()
        sendCommand("wifi.pcap.stop")
    }

    /** Ataque handshake: captura SOLO EAPOL (+beacons) en la placa, luego abre la captura. */
    fun startHandshake(ch: Int) {
        sendCommand("wifi.handshake.start $ch")
        viewModelScope.launch { delay(1800); pcap.start() }
    }

    fun stopHandshake() {
        pcap.stop()
        sendCommand("wifi.handshake.stop")
    }

    // ----------------------------------------------------------- connection

    fun connect() = ble.startScanAndConnect()
    fun disconnect() = ble.disconnect()

    fun sendCommand(cmd: String) {
        val trimmed = cmd.trim()
        if (trimmed.isEmpty()) return
        appendConsole("> $trimmed")
        ble.send(trimmed)
    }

    fun clearConsole() {
        _console.value = emptyList()
    }

    // --------------------------------------------------------- quick actions

    fun wifiScan() {
        _apList.value = emptyList()
        sendCommand("wifi.scan")
    }

    private val _bleScanning = MutableStateFlow(false)
    val bleScanning: StateFlow<Boolean> = _bleScanning.asStateFlow()

    /** Escanea BLE con la radio del TELEFONO (la placa es inestable escaneando). */
    fun bleScan() {
        if (_bleScanning.value) return
        _bleList.value = emptyList()
        _bleScanning.value = true
        appendConsole("> ble.scan (teléfono)")
        val seen = java.util.Collections.synchronizedSet(HashSet<String>())
        ble.scanNearby(
            onDevice = { name, addr, rssi ->
                if (seen.add(addr)) {
                    _bleList.value = _bleList.value + BleRow(seen.size.toString(), name, rssi.toString(), addr)
                }
            },
            onDone = {
                _bleScanning.value = false
                appendConsole("OK|ble.scan (teléfono) done=${seen.size}")
            }
        )
    }

    fun loraRssi() = sendCommand("lora.rssi")

    fun toggleLoraSniff() {
        val next = !_loraSniffing.value
        _loraSniffing.value = next
        sendCommand(if (next) "lora.sniff.start" else "lora.sniff.stop")
    }

    fun gpsStatus() = sendCommand("gps.status")

    private val _nmeaRunning = MutableStateFlow(false)
    val nmeaRunning: StateFlow<Boolean> = _nmeaRunning.asStateFlow()
    fun toggleNmea() {
        val next = !_nmeaRunning.value
        _nmeaRunning.value = next
        sendCommand(if (next) "gps.nmea.start" else "gps.nmea.stop")
    }

    fun batt() = sendCommand("sys.batt")

    fun loraScan() = sendCommand("lora.scan")

    fun loraPing() = sendCommand("lora.ping")

    fun loraTx(text: String) { if (text.isNotBlank()) sendCommand("lora.tx ${text.trim()}") }
    fun loraFreq(mhz: String) { if (mhz.isNotBlank()) sendCommand("lora.freq ${mhz.trim()}") }

    // módulos add-on (devuelven "deshabilitado" hasta montar el circuito)
    fun irRx() = sendCommand("ir.rx")
    fun nfcScan() = sendCommand("nfc.scan")
    fun subghzRx() = sendCommand("subghz.rx")

    /** Deteccion de trackers desde el TELEFONO (la placa es inestable con la app conectada). */
    fun bleTrack() {
        if (_bleScanning.value) return
        _bleList.value = emptyList()
        _bleScanning.value = true
        appendConsole("> ble.track (teléfono)")
        val seen = java.util.Collections.synchronizedSet(HashSet<String>())
        ble.scanTrackers(
            onFound = { kind, addr, rssi ->
                if (seen.add(addr)) {
                    _bleList.value = _bleList.value + BleRow("!", "⚠ $kind", rssi.toString(), addr)
                    appendConsole("TRACK|$kind|$rssi|$addr")
                }
            },
            onDone = {
                _bleScanning.value = false
                appendConsole("OK|ble.track (teléfono) encontrados=${seen.size}")
            }
        )
    }

    fun toggleMesh() {
        val next = !_meshRunning.value
        _meshRunning.value = next
        sendCommand(if (next) "mesh.start" else "mesh.stop")
    }

    fun toggleSniff() {
        val next = !_sniffRunning.value
        _sniffRunning.value = next
        sendCommand(if (next) "wifi.sniff.start hop" else "wifi.sniff.stop")
    }

    fun toggleWardrive() {
        val next = !_wardriving.value
        _wardriving.value = next
        sendCommand(if (next) "war.start" else "war.stop")
    }

    // ----------------------------------------------------------- offensive

    fun wifiAllow(bssid: String) {
        if (bssid.isNotBlank()) sendCommand("wifi.allow ${bssid.trim()}")
    }

    fun toggleDeauth(bssid: String, ch: String) {
        val next = !_deauthRunning.value
        _deauthRunning.value = next
        if (next) {
            val chPart = if (ch.isBlank()) "" else " ${ch.trim()}"
            sendCommand("wifi.deauth.start ${bssid.trim()}$chPart")
        } else {
            sendCommand("wifi.deauth.stop")
        }
    }

    fun toggleBeacon(ssids: String) {
        val next = !_beaconRunning.value
        _beaconRunning.value = next
        if (next) {
            sendCommand("wifi.beacon.start ${ssids.trim()}")
        } else {
            sendCommand("wifi.beacon.stop")
        }
    }

    fun toggleFlood() {
        val next = !_floodRunning.value
        _floodRunning.value = next
        sendCommand(if (next) "wifi.beacon.flood" else "wifi.beacon.flood.stop")
    }

    fun toggleKarma() {
        val next = !_karmaRunning.value
        _karmaRunning.value = next
        if (next) {
            karmaMap.clear()
            _karmaList.value = emptyList()
            sendCommand("wifi.karma.start")
        } else {
            sendCommand("wifi.karma.stop")
        }
    }

    /** Pide a la placa el acumulado de SSIDs cosechados (emite KARMA|mac|ssid). */
    fun requestKarmaList() = sendCommand("wifi.karma.list")

    fun clearKarma() {
        karmaMap.clear()
        _karmaList.value = emptyList()
    }

    fun togglePcap(ch: String) {
        val next = !_pcapRunning.value
        _pcapRunning.value = next
        if (next) {
            val chPart = if (ch.isBlank()) "" else " ${ch.trim()}"
            sendCommand("wifi.pcap.start$chPart")
        } else {
            sendCommand("wifi.pcap.stop")
        }
    }

    fun togglePortal(ssid: String) {
        val next = !_portalRunning.value
        _portalRunning.value = next
        if (next) {
            sendCommand("wifi.portal.start ${ssid.trim().ifBlank { "LAB-Free-WiFi" }}")
        } else {
            sendCommand("wifi.portal.stop")
        }
    }

    /** near=true -> baja potencia TX: solo pega a un equipo pegado a la placa (~10-20cm). */
    fun bleSpam(kind: String, near: Boolean = false) =
        sendCommand("ble.spam.start $kind${if (near) " near" else ""}")
    fun bleSpamStop() = sendCommand("ble.spam.stop")

    private val _jamRunning = MutableStateFlow(false)
    val jamRunning: StateFlow<Boolean> = _jamRunning.asStateFlow()
    fun toggleJam() {
        val next = !_jamRunning.value
        _jamRunning.value = next
        sendCommand(if (next) "ble.jam.start" else "ble.jam.stop")
    }

    /** nRF24 jammer 2.4GHz (requiere modulo). Corta TODO 2.4GHz incl. esta conexion BLE
     *  -> auto-stop por tiempo en el firmware. Se detecta via sys.info (rf24=1). */
    fun rf24Jam(secs: Int = 15) = sendCommand("rf24.jam.start $secs")
    fun rf24Test() = sendCommand("rf24.test")

    companion object {
        private const val MAX_CONSOLE_LINES = 500
    }
}
