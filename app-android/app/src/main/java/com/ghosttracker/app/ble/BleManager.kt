package com.ghosttracker.app.ble

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import java.util.ArrayDeque
import java.util.UUID
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow

/**
 * Maneja scan / connect / GATT / notify / write contra un dispositivo que expone
 * el Nordic UART Service (NUS). Expone connectionState y un flujo de lineas entrantes
 * (ya separadas por '\n').
 */
@SuppressLint("MissingPermission")
class BleManager(context: Context) {

    private val appContext = context.applicationContext
    private val bluetoothManager =
        appContext.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
    private val adapter get() = bluetoothManager.adapter

    private val mainHandler = Handler(Looper.getMainLooper())

    private val _connectionState = MutableStateFlow(ConnectionState.DISCONNECTED)
    val connectionState: StateFlow<ConnectionState> = _connectionState.asStateFlow()

    private val _lines = MutableSharedFlow<String>(replay = 0, extraBufferCapacity = 256)
    /** Cada emision es una linea completa recibida del dispositivo (sin el '\n'). */
    val lines: SharedFlow<String> = _lines.asSharedFlow()

    private val _deviceName = MutableStateFlow<String?>(null)
    val deviceName: StateFlow<String?> = _deviceName.asStateFlow()

    private var gatt: BluetoothGatt? = null
    private var rxChar: BluetoothGattCharacteristic? = null // write (app -> device)
    private var txChar: BluetoothGattCharacteristic? = null // notify (device -> app)

    private var scanning = false
    private var autoReconnect = true
    private var mtu = DEFAULT_MTU

    private val rxBuffer = StringBuilder()

    // Cola de escrituras (BLE solo admite una escritura en vuelo a la vez).
    private val writeQueue = ArrayDeque<ByteArray>()
    private var writeInFlight = false

    // ---------------------------------------------------------------- scanning

    fun isBluetoothReady(): Boolean = adapter?.isEnabled == true

    fun startScanAndConnect() {
        val scanner = adapter?.bluetoothLeScanner ?: return
        if (scanning) return
        if (_connectionState.value == ConnectionState.CONNECTED) return

        autoReconnect = true
        _connectionState.value = ConnectionState.SCANNING
        scanning = true

        // Filtrar por UUID de servicio (NUS) es mas confiable que por nombre:
        // muchos teléfonos no matchean setDeviceName si el nombre va en el scan-response.
        val filters = listOf(
            ScanFilter.Builder()
                .setServiceUuid(android.os.ParcelUuid(NUS_SERVICE))
                .build()
        )
        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()
        scanner.startScan(filters, settings, scanCallback)

        // Corte de seguridad del scan.
        mainHandler.postDelayed({
            if (scanning && _connectionState.value == ConnectionState.SCANNING) {
                stopScan()
                _connectionState.value = ConnectionState.DISCONNECTED
            }
        }, SCAN_TIMEOUT_MS)
    }

    private fun stopScan() {
        if (!scanning) return
        scanning = false
        adapter?.bluetoothLeScanner?.stopScan(scanCallback)
    }

    // --- scan BLE "ambiental" desde el telefono (lista dispositivos cercanos) ---
    private var nearbyScanning = false
    private var onNearbyDevice: ((String, String, Int) -> Unit)? = null
    private val nearbyCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val name = result.device?.name ?: result.scanRecord?.deviceName ?: ""
            onNearbyDevice?.invoke(name, result.device.address, result.rssi)
        }
    }

    /** Escanea BLE con la radio del telefono (funciona aun conectado al GhostTracker). */
    fun scanNearby(durationMs: Long = 6000, onDevice: (String, String, Int) -> Unit, onDone: () -> Unit) {
        val scanner = adapter?.bluetoothLeScanner ?: run { onDone(); return }
        if (nearbyScanning) return
        nearbyScanning = true
        onNearbyDevice = onDevice
        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()
        scanner.startScan(null, settings, nearbyCallback)
        mainHandler.postDelayed({
            if (nearbyScanning) {
                nearbyScanning = false
                try { scanner.stopScan(nearbyCallback) } catch (_: Exception) {}
                onDone()
            }
        }, durationMs)
    }

    // --- deteccion de trackers (AirTag/FindMy, Tile, SmartTag) desde el telefono ---
    private var trackerScanning = false
    private var onTracker: ((String, String, Int) -> Unit)? = null
    private val trackerCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val rec = result.scanRecord ?: return
            var kind: String? = null
            val msd = rec.manufacturerSpecificData
            if (msd != null) {
                for (i in 0 until msd.size()) {
                    when (msd.keyAt(i)) {
                        0x004C -> {  // Apple
                            val d = msd.valueAt(i)
                            kind = if (d != null && d.isNotEmpty() && d[0].toInt() and 0xFF == 0x12)
                                "AirTag/FindMy" else "Apple"
                        }
                        0x0075 -> kind = "Samsung SmartTag"
                    }
                }
            }
            if (kind == null) {
                for (u in rec.serviceUuids ?: emptyList()) {
                    val s = u.uuid.toString().lowercase()
                    if (s.startsWith("0000feed") || s.startsWith("0000feec")) { kind = "Tile"; break }
                    if (s.startsWith("0000fd5a")) { kind = "Samsung SmartTag"; break }
                }
            }
            if (kind != null) onTracker?.invoke(kind, result.device.address, result.rssi)
        }
    }

    fun scanTrackers(durationMs: Long = 8000, onFound: (String, String, Int) -> Unit, onDone: () -> Unit) {
        val scanner = adapter?.bluetoothLeScanner ?: run { onDone(); return }
        if (trackerScanning) return
        trackerScanning = true
        onTracker = onFound
        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
        scanner.startScan(null, settings, trackerCallback)
        mainHandler.postDelayed({
            if (trackerScanning) {
                trackerScanning = false
                try { scanner.stopScan(trackerCallback) } catch (_: Exception) {}
                onDone()
            }
        }, durationMs)
    }

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val name = result.device?.name ?: result.scanRecord?.deviceName
            val hasNus = result.scanRecord?.serviceUuids
                ?.any { it.uuid == NUS_SERVICE } == true
            if (hasNus || name == TARGET_NAME) {
                stopScan()
                connectTo(result.device)
            }
        }

        override fun onScanFailed(errorCode: Int) {
            scanning = false
            _connectionState.value = ConnectionState.DISCONNECTED
            _lines.tryEmit("ERR|scan failed code=$errorCode")
        }
    }

    // --------------------------------------------------------------- connect

    private fun connectTo(device: BluetoothDevice) {
        _connectionState.value = ConnectionState.CONNECTING
        _deviceName.value = device.name
        gatt = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            device.connectGatt(appContext, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
        } else {
            device.connectGatt(appContext, false, gattCallback)
        }
    }

    fun disconnect() {
        autoReconnect = false
        stopScan()
        gatt?.disconnect()
    }

    /** Llama al metodo oculto BluetoothGatt.refresh() para purgar la cache GATT. */
    private fun refreshDeviceCache(g: BluetoothGatt): Boolean = try {
        val m = g.javaClass.getMethod("refresh")
        (m.invoke(g) as? Boolean) ?: false
    } catch (e: Exception) {
        false
    }

    private fun cleanupGatt() {
        rxChar = null
        txChar = null
        writeQueue.clear()
        writeInFlight = false
        rxBuffer.setLength(0)
        gatt?.close()
        gatt = null
    }

    // ------------------------------------------------------------------ write

    /** Envia un comando crudo; agrega '\n' si falta y fragmenta segun el MTU. */
    fun send(command: String) {
        val char = rxChar ?: return
        val line = if (command.endsWith("\n")) command else "$command\n"
        val bytes = line.toByteArray(Charsets.UTF_8)
        val chunkSize = (mtu - 3).coerceAtLeast(20)

        synchronized(writeQueue) {
            var offset = 0
            while (offset < bytes.size) {
                val end = minOf(offset + chunkSize, bytes.size)
                writeQueue.add(bytes.copyOfRange(offset, end))
                offset = end
            }
        }
        char // keep reference
        drainWriteQueue()
    }

    private fun drainWriteQueue() {
        val g = gatt ?: return
        val char = rxChar ?: return
        synchronized(writeQueue) {
            if (writeInFlight) return
            val chunk = writeQueue.poll() ?: return
            writeInFlight = true
            writeChunk(g, char, chunk)
        }
    }

    @Suppress("DEPRECATION")
    private fun writeChunk(g: BluetoothGatt, char: BluetoothGattCharacteristic, chunk: ByteArray) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            g.writeCharacteristic(
                char,
                chunk,
                BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
            )
        } else {
            char.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
            char.value = chunk
            g.writeCharacteristic(char)
        }
    }

    private fun onWriteComplete() {
        synchronized(writeQueue) {
            writeInFlight = false
        }
        drainWriteQueue()
    }

    // ------------------------------------------------------------ gatt events

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            when (newState) {
                BluetoothProfile.STATE_CONNECTED -> {
                    _connectionState.value = ConnectionState.CONNECTING
                    // Limpiar la cache GATT de Android (cachea por MAC y puede servir una
                    // tabla vieja de otra version del firmware). Metodo oculto via reflexion.
                    refreshDeviceCache(g)
                    // Descubrir servicios directo (con delay, mas confiable en Android).
                    mainHandler.postDelayed({ gatt?.discoverServices() }, 600)
                }
                BluetoothProfile.STATE_DISCONNECTED -> {
                    val wasConnected = _connectionState.value == ConnectionState.CONNECTED
                    cleanupGatt()
                    _connectionState.value = ConnectionState.DISCONNECTED
                    if (autoReconnect && wasConnected) {
                        mainHandler.postDelayed({ startScanAndConnect() }, RECONNECT_DELAY_MS)
                    }
                }
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, newMtu: Int, status: Int) {
            if (status == BluetoothGatt.GATT_SUCCESS) mtu = newMtu
            // NO descubrir aca: el descubrimiento se dispara al conectar.
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                _lines.tryEmit("ERR|service discovery status=$status")
                return
            }
            // Buscar las caracteristicas NUS en CUALQUIER servicio: algunas pilas
            // (BLEStream del core esp32) exponen el UUID de servicio distinto al 6E400001.
            var rx: BluetoothGattCharacteristic? = null
            var tx0: BluetoothGattCharacteristic? = null
            for (svc in g.services) {
                svc.getCharacteristic(NUS_RX)?.let { rx = it }
                svc.getCharacteristic(NUS_TX)?.let { tx0 = it }
            }
            rxChar = rx
            txChar = tx0
            val tx = txChar
            if (rxChar == null || tx == null) {
                _lines.tryEmit("ERR|NUS characteristics not found")
                g.disconnect()
                return
            }
            enableNotifications(g, tx)
        }

        @Suppress("DEPRECATION")
        private fun enableNotifications(g: BluetoothGatt, tx: BluetoothGattCharacteristic) {
            g.setCharacteristicNotification(tx, true)
            val cccd = tx.getDescriptor(CCCD_UUID)
            if (cccd == null) {
                _lines.tryEmit("ERR|CCCD not found")
                return
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                g.writeDescriptor(cccd, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
            } else {
                cccd.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                g.writeDescriptor(cccd)
            }
        }

        override fun onDescriptorWrite(
            g: BluetoothGatt,
            descriptor: BluetoothGattDescriptor,
            status: Int
        ) {
            if (descriptor.uuid == CCCD_UUID) {
                _connectionState.value = ConnectionState.CONNECTED
                // pedir MTU grande recien ahora (throughput), sin bloquear la conexion
                g.requestMtu(REQUESTED_MTU)
            }
        }

        override fun onCharacteristicWrite(
            g: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            status: Int
        ) {
            onWriteComplete()
        }

        // Android 13+
        override fun onCharacteristicChanged(
            g: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray
        ) {
            if (characteristic.uuid == NUS_TX) handleIncoming(value)
        }

        // Pre Android 13
        @Suppress("DEPRECATION")
        override fun onCharacteristicChanged(
            g: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic
        ) {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU &&
                characteristic.uuid == NUS_TX
            ) {
                handleIncoming(characteristic.value ?: ByteArray(0))
            }
        }
    }

    /** Acumula fragmentos y emite lineas completas separadas por '\n'. */
    private fun handleIncoming(data: ByteArray) {
        rxBuffer.append(String(data, Charsets.UTF_8))
        var idx = rxBuffer.indexOf("\n")
        while (idx >= 0) {
            val line = rxBuffer.substring(0, idx).trimEnd('\r')
            rxBuffer.delete(0, idx + 1)
            if (line.isNotEmpty()) _lines.tryEmit(line)
            idx = rxBuffer.indexOf("\n")
        }
    }

    companion object {
        const val TARGET_NAME = "GhostTracker"

        val NUS_SERVICE: UUID = UUID.fromString("6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
        val NUS_RX: UUID = UUID.fromString("6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
        val NUS_TX: UUID = UUID.fromString("6E400003-B5A3-F393-E0A9-E50E24DCCA9E")
        val CCCD_UUID: UUID = UUID.fromString("00002902-0000-1000-8000-00805F9B34FB")

        private const val REQUESTED_MTU = 247
        private const val DEFAULT_MTU = 23
        private const val SCAN_TIMEOUT_MS = 15_000L
        private const val RECONNECT_DELAY_MS = 1_500L
    }
}
