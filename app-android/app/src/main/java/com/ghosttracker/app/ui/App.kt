package com.ghosttracker.app.ui

import android.Manifest
import android.os.Build
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.ui.draw.clip
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Bluetooth
import androidx.compose.material.icons.filled.Terminal
import androidx.compose.material.icons.filled.Dashboard
import androidx.compose.material.icons.filled.Warning
import androidx.compose.material.icons.filled.Place
import androidx.compose.material.icons.filled.NetworkCheck
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationBarItemDefaults
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.TopAppBarDefaults
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.delay
import androidx.core.content.ContextCompat
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.ghosttracker.app.ble.ConnectionState
import com.ghosttracker.app.vm.GhostViewModel

private fun requiredPermissions(): Array<String> =
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
        arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
    } else {
        arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
    }

@Composable
fun AppRoot(vm: GhostViewModel) {
    var showSplash by remember { mutableStateOf(true) }
    LaunchedEffect(Unit) { delay(2400); showSplash = false }
    if (showSplash) SplashScreen() else MainScaffold(vm)
}

@Composable
private fun SplashScreen() {
    Box(
        Modifier
            .fillMaxSize()
            .background(Ghost.Bg),
        contentAlignment = Alignment.Center
    ) {
        // halo detrás del fantasma
        Box(
            Modifier
                .size(260.dp)
                .background(
                    Brush.radialGradient(
                        listOf(Ghost.Green.copy(alpha = 0.18f), Color.Transparent)
                    ),
                    shape = CircleShape
                )
        )
        Column(horizontalAlignment = Alignment.CenterHorizontally) {
            Text("👻", fontSize = 76.sp)
            Spacer(Modifier.height(10.dp))
            Text("GhostTracker", color = Ghost.Ink, fontSize = 38.sp, fontWeight = FontWeight.Bold)
            Spacer(Modifier.height(2.dp))
            Text(
                "Flipper casero · Heltec Wireless Tracker",
                color = Ghost.InkDim, fontSize = 13.sp, textAlign = TextAlign.Center
            )
            Spacer(Modifier.height(44.dp))
            Box(
                Modifier
                    .clip(RoundedCornerShape(999.dp))
                    .background(Ghost.SurfaceHi)
                    .padding(horizontal = 16.dp, vertical = 8.dp)
            ) {
                Text("nerdadas.com", color = Ghost.Green, fontSize = 18.sp,
                    fontWeight = FontWeight.SemiBold, fontFamily = FontFamily.Monospace)
            }
            Spacer(Modifier.height(10.dp))
            Text("Jeremías Palazzesi", color = Ghost.InkDim, fontSize = 14.sp)
        }
    }
}

/** Chip de estado (punto + texto) para la barra superior. */
@Composable
private fun StatusChip(connState: ConnectionState) {
    val (dot, label) = when (connState) {
        ConnectionState.CONNECTED -> Ghost.Green to "conectado"
        ConnectionState.CONNECTING -> Ghost.Amber to "conectando"
        ConnectionState.SCANNING -> Ghost.Cyan to "buscando"
        ConnectionState.DISCONNECTED -> Ghost.InkDim to "sin enlace"
    }
    Row(
        Modifier
            .clip(RoundedCornerShape(999.dp))
            .background(MaterialTheme.colorScheme.surfaceVariant)
            .padding(horizontal = 10.dp, vertical = 6.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Box(Modifier.size(8.dp).clip(CircleShape).background(dot))
        Spacer(Modifier.width(6.dp))
        Text(label, fontSize = 12.sp, color = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

/** Encabezado de sección con barra de acento. */
@Composable
private fun SectionHeader(text: String, modifier: Modifier = Modifier) {
    Row(modifier.padding(top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        Box(Modifier.size(3.dp, 18.dp).clip(RoundedCornerShape(2.dp))
            .background(MaterialTheme.colorScheme.primary))
        Spacer(Modifier.width(8.dp))
        Text(text, style = MaterialTheme.typography.titleMedium)
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun MainScaffold(vm: GhostViewModel) {
    var tab by rememberSaveable { mutableIntStateOf(0) }
    val connState by vm.connectionState.collectAsStateWithLifecycle()

    Scaffold(
        containerColor = MaterialTheme.colorScheme.background,
        topBar = {
            TopAppBar(
                title = {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text("👻", fontSize = 20.sp)
                        Spacer(Modifier.width(8.dp))
                        Text("GhostTracker", fontWeight = FontWeight.Bold)
                    }
                },
                actions = { StatusChip(connState); Spacer(Modifier.width(12.dp)) },
                colors = TopAppBarDefaults.topAppBarColors(
                    containerColor = MaterialTheme.colorScheme.surface,
                    titleContentColor = MaterialTheme.colorScheme.onSurface
                )
            )
        },
        bottomBar = {
            NavigationBar(containerColor = MaterialTheme.colorScheme.surface) {
                val items = listOf(
                    Icons.Filled.Bluetooth to "Conexión",
                    Icons.Filled.Terminal to "Consola",
                    Icons.Filled.Dashboard to "Rápidos",
                    Icons.Filled.Warning to "Ofensivo",
                    Icons.Filled.Place to "Wardrive",
                    Icons.Filled.NetworkCheck to "PCAP",
                )
                items.forEachIndexed { i, (icon, label) ->
                    NavigationBarItem(
                        selected = tab == i,
                        onClick = { tab = i },
                        icon = { Icon(icon, null) },
                        label = { Text(label, fontSize = 11.sp) },
                        alwaysShowLabel = false,
                        colors = NavigationBarItemDefaults.colors(
                            selectedIconColor = MaterialTheme.colorScheme.onPrimary,
                            indicatorColor = MaterialTheme.colorScheme.primary,
                            selectedTextColor = MaterialTheme.colorScheme.primary,
                            unselectedIconColor = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                    )
                }
            }
        }
    ) { padding ->
        Column(Modifier.padding(padding).fillMaxSize()) {
            when (tab) {
                0 -> ConnectionScreen(vm, connState)
                1 -> ConsoleScreen(vm)
                2 -> QuickScreen(vm)
                3 -> OffensiveScreen(vm)
                4 -> WardriveScreen(vm)
                else -> PcapScreen(vm)
            }
        }
    }
}

private fun connStateLabel(s: ConnectionState): String = when (s) {
    ConnectionState.DISCONNECTED -> "desconectado"
    ConnectionState.SCANNING -> "buscando…"
    ConnectionState.CONNECTING -> "conectando…"
    ConnectionState.CONNECTED -> "conectado"
}

@Composable
private fun ConnectionScreen(vm: GhostViewModel, connState: ConnectionState) {
    val context = LocalContext.current
    val deviceName by vm.deviceName.collectAsStateWithLifecycle()
    var pendingConnect by remember { mutableStateOf(false) }

    val launcher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { result ->
        val granted = result.values.all { it }
        if (granted && pendingConnect) {
            pendingConnect = false
            vm.connect()
        } else if (!granted) {
            pendingConnect = false
            vm.localLog("ERR|permisos BLE denegados")
        }
    }

    fun onConnectClick() {
        val missing = requiredPermissions().any {
            ContextCompat.checkSelfPermission(context, it) !=
                android.content.pm.PackageManager.PERMISSION_GRANTED
        }
        if (missing) {
            pendingConnect = true
            launcher.launch(requiredPermissions())
        } else {
            vm.connect()
        }
    }

    Column(
        Modifier.fillMaxSize().padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        Card(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Text("Estado", style = MaterialTheme.typography.titleMedium)
                Text(connStateLabel(connState), style = MaterialTheme.typography.headlineSmall)
                deviceName?.let { Text("Dispositivo: $it") }
            }
        }

        val connected = connState == ConnectionState.CONNECTED
        val busy = connState == ConnectionState.SCANNING || connState == ConnectionState.CONNECTING

        Button(
            onClick = { onConnectClick() },
            enabled = !connected && !busy,
            modifier = Modifier.fillMaxWidth()
        ) {
            Text(if (busy) "Buscando/Conectando…" else "Buscar / Conectar")
        }

        OutlinedButton(
            onClick = { vm.disconnect() },
            enabled = connected || busy,
            modifier = Modifier.fillMaxWidth()
        ) {
            Text("Desconectar")
        }

        Text(
            "Escanea por nombre \"GhostTracker\" y conecta al Nordic UART Service. " +
                "Reconexión automática al perder el enlace.",
            style = MaterialTheme.typography.bodySmall
        )

        Spacer(Modifier.weight(1f))

        var confirmOff by remember { mutableStateOf(false) }
        if (!confirmOff) {
            OutlinedButton(
                onClick = { confirmOff = true },
                enabled = connected,
                modifier = Modifier.fillMaxWidth(),
                colors = ButtonDefaults.outlinedButtonColors(
                    contentColor = MaterialTheme.colorScheme.error)
            ) { Text("Apagar dispositivo") }
        } else {
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = { confirmOff = false }, modifier = Modifier.weight(1f)) {
                    Text("Cancelar")
                }
                Button(
                    onClick = { vm.sendCommand("sys.off"); confirmOff = false },
                    modifier = Modifier.weight(1f),
                    colors = ButtonDefaults.buttonColors(containerColor = MaterialTheme.colorScheme.error)
                ) { Text("Apagar") }
            }
        }
        Text("El equipo entra en deep sleep. Se enciende con RESET o el botón USER.",
            style = MaterialTheme.typography.bodySmall)
    }
}

@Composable
private fun ConsoleScreen(vm: GhostViewModel) {
    val lines by vm.console.collectAsStateWithLifecycle()
    var input by rememberSaveable { mutableStateOf("") }
    val listState = rememberLazyListState()

    LaunchedEffect(lines.size) {
        if (lines.isNotEmpty()) listState.animateScrollToItem(lines.size - 1)
    }

    Column(Modifier.fillMaxSize().padding(8.dp)) {
        LazyColumn(
            state = listState,
            modifier = Modifier.weight(1f).fillMaxWidth()
        ) {
            items(lines) { line ->
                Text(
                    text = line,
                    color = prefixColor(line),
                    fontFamily = FontFamily.Monospace,
                    fontSize = 12.sp
                )
            }
        }
        Spacer(Modifier.height(6.dp))
        Row(
            Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            OutlinedTextField(
                value = input,
                onValueChange = { input = it },
                modifier = Modifier.weight(1f),
                singleLine = true,
                label = { Text("comando") }
            )
            Button(onClick = {
                vm.sendCommand(input)
                input = ""
            }) { Text("Enviar") }
        }
        Row(
            Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            OutlinedButton(onClick = { vm.sendCommand("help") }) { Text("help") }
            OutlinedButton(onClick = { vm.sendCommand("sys.info") }) { Text("sys.info") }
            OutlinedButton(onClick = { vm.sendCommand("sys.status") }) { Text("sys.status") }
            Spacer(Modifier.weight(1f))
            IconButton(onClick = { vm.clearConsole() }) {
                Icon(Icons.Filled.Warning, contentDescription = "limpiar")
            }
        }
    }
}

@Composable
private fun QuickScreen(vm: GhostViewModel) {
    val apList by vm.apList.collectAsStateWithLifecycle()
    val bleList by vm.bleList.collectAsStateWithLifecycle()
    val sniffing by vm.loraSniffing.collectAsStateWithLifecycle()
    val wardriving by vm.wardriving.collectAsStateWithLifecycle()
    val wifiSniffing by vm.sniffRunning.collectAsStateWithLifecycle()
    val meshRunning by vm.meshRunning.collectAsStateWithLifecycle()
    val bleScanning by vm.bleScanning.collectAsStateWithLifecycle()
    val nmeaRunning by vm.nmeaRunning.collectAsStateWithLifecycle()
    val jamRunning by vm.jamRunning.collectAsStateWithLifecycle()
    var loraTxText by rememberSaveable { mutableStateOf("") }
    var loraFreqText by rememberSaveable { mutableStateOf("") }

    Column(
        Modifier.fillMaxSize().padding(12.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        SectionHeader("Reconocimiento")
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.wifiScan() }, modifier = Modifier.weight(1f)) { Text("WiFi Scan") }
            Button(onClick = { vm.bleScan() }, modifier = Modifier.weight(1f)) {
                Text(if (bleScanning) "Escaneando…" else "BLE Scan (tel.)")
            }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.toggleSniff() }, modifier = Modifier.weight(1f)) {
                Text(if (wifiSniffing) "Sniffer ON" else "WiFi Sniffer")
            }
            Button(onClick = { vm.bleTrack() }, modifier = Modifier.weight(1f)) { Text("Trackers") }
        }

        SectionHeader("LoRa")
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.loraRssi() }, modifier = Modifier.weight(1f)) { Text("LoRa RSSI") }
            Button(onClick = { vm.toggleLoraSniff() }, modifier = Modifier.weight(1f)) {
                Text(if (sniffing) "LoRa Sniff ON" else "LoRa Sniff")
            }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.loraScan() }, modifier = Modifier.weight(1f)) { Text("LoRa Espectro") }
            Button(onClick = { vm.loraPing() }, modifier = Modifier.weight(1f)) { Text("LoRa Ping") }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.toggleMesh() }, modifier = Modifier.weight(1f)) {
                Text(if (meshRunning) "Meshtastic ON" else "Meshtastic")
            }
            Button(
                onClick = { vm.toggleJam() }, modifier = Modifier.weight(1f),
                colors = androidx.compose.material3.ButtonDefaults.buttonColors(
                    containerColor = if (jamRunning) MaterialTheme.colorScheme.error
                    else MaterialTheme.colorScheme.primary
                )
            ) { Text(if (jamRunning) "BLE Jammer ON" else "BLE Jammer") }
        }
        SectionHeader("GPS / Energía")
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.gpsStatus() }, modifier = Modifier.weight(1f)) { Text("GPS Status") }
            Button(onClick = { vm.toggleWardrive() }, modifier = Modifier.weight(1f)) {
                Text(if (wardriving) "Wardrive ON" else "Wardrive")
            }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.batt() }, modifier = Modifier.weight(1f)) { Text("Batería") }
            Button(onClick = { vm.toggleNmea() }, modifier = Modifier.weight(1f)) {
                Text(if (nmeaRunning) "NMEA ON" else "GPS NMEA")
            }
        }

        SectionHeader("LoRa TX / frecuencia")
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(
                value = loraTxText, onValueChange = { loraTxText = it },
                label = { Text("texto LoRa TX") }, singleLine = true,
                modifier = Modifier.weight(1f)
            )
            Button(onClick = { vm.loraTx(loraTxText); loraTxText = "" }) { Text("TX") }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(
                value = loraFreqText, onValueChange = { loraFreqText = it },
                label = { Text("freq MHz (ej 915)") }, singleLine = true,
                modifier = Modifier.weight(1f)
            )
            Button(onClick = { vm.loraFreq(loraFreqText) }) { Text("Set") }
        }

        SectionHeader("Módulos add-on")
        Text("Se activan al montar el circuito", style = MaterialTheme.typography.bodySmall)
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            OutlinedButton(onClick = { vm.irRx() }, modifier = Modifier.weight(1f)) { Text("IR") }
            OutlinedButton(onClick = { vm.nfcScan() }, modifier = Modifier.weight(1f)) { Text("NFC") }
            OutlinedButton(onClick = { vm.subghzRx() }, modifier = Modifier.weight(1f)) { Text("433") }
        }

        if (apList.isNotEmpty()) {
            Text("Access Points (${apList.size})", style = MaterialTheme.typography.titleMedium)
            apList.forEach { ap ->
                Card(Modifier.fillMaxWidth(), colors = CardDefaults.cardColors()) {
                    Column(Modifier.padding(8.dp)) {
                        Text(
                            if (ap.ssid.isBlank()) "<oculto>" else ap.ssid,
                            style = MaterialTheme.typography.bodyLarge,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis
                        )
                        Text(
                            "ch ${ap.ch} · ${ap.rssi} dBm · ${ap.enc} · ${ap.bssid}",
                            style = MaterialTheme.typography.bodySmall,
                            fontFamily = FontFamily.Monospace
                        )
                    }
                }
            }
        }

        if (bleList.isNotEmpty()) {
            Text("Dispositivos BLE (${bleList.size})", style = MaterialTheme.typography.titleMedium)
            bleList.forEach { d ->
                Card(Modifier.fillMaxWidth()) {
                    Column(Modifier.padding(8.dp)) {
                        Text(
                            if (d.name.isBlank()) "<sin nombre>" else d.name,
                            style = MaterialTheme.typography.bodyLarge,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis
                        )
                        Text(
                            "${d.rssi} dBm · ${d.addr}",
                            style = MaterialTheme.typography.bodySmall,
                            fontFamily = FontFamily.Monospace
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun OffensiveScreen(vm: GhostViewModel) {
    val deauth by vm.deauthRunning.collectAsStateWithLifecycle()
    val beacon by vm.beaconRunning.collectAsStateWithLifecycle()
    val flood by vm.floodRunning.collectAsStateWithLifecycle()
    val karma by vm.karmaRunning.collectAsStateWithLifecycle()
    val pcap by vm.pcapRunning.collectAsStateWithLifecycle()
    val portal by vm.portalRunning.collectAsStateWithLifecycle()
    val jam by vm.jamRunning.collectAsStateWithLifecycle()
    val apList by vm.apList.collectAsStateWithLifecycle()
    val karmaList by vm.karmaList.collectAsStateWithLifecycle()
    var spamNear by rememberSaveable { mutableStateOf(true) }
    var bssid by rememberSaveable { mutableStateOf("") }
    var ch by rememberSaveable { mutableStateOf("") }
    var ssids by rememberSaveable { mutableStateOf("") }
    var portalSsid by rememberSaveable { mutableStateOf("") }
    var pcapCh by rememberSaveable { mutableStateOf("") }

    Column(
        Modifier.fillMaxSize().padding(16.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        Card(
            Modifier.fillMaxWidth(),
            colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.errorContainer)
        ) {
            Row(Modifier.padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
                Text("⚠", fontSize = 20.sp, color = MaterialTheme.colorScheme.onErrorContainer)
                Spacer(Modifier.width(10.dp))
                Text(
                    "Deauth y beacon solo contra tu PROPIA red aislada. Contra terceros es ilegal.",
                    color = MaterialTheme.colorScheme.onErrorContainer,
                    style = MaterialTheme.typography.bodyMedium
                )
            }
        }

        // --- Objetivo desde los escaneos (no a mano) ---
        Button(onClick = { vm.wifiScan() }, modifier = Modifier.fillMaxWidth()) {
            Text("Escanear redes WiFi")
        }
        if (apList.isNotEmpty()) {
            Text("Objetivo (tocá una red) — ${apList.size}",
                style = MaterialTheme.typography.titleSmall)
            apList.forEach { ap ->
                val selected = ap.bssid == bssid
                Card(
                    Modifier.fillMaxWidth().clickable {
                        bssid = ap.bssid
                        ch = ap.ch
                        if (portalSsid.isBlank()) portalSsid = ap.ssid
                    },
                    colors = CardDefaults.cardColors(
                        containerColor = if (selected)
                            MaterialTheme.colorScheme.primaryContainer
                        else MaterialTheme.colorScheme.surfaceVariant
                    )
                ) {
                    Column(Modifier.padding(8.dp)) {
                        Text(
                            (if (selected) "✓ " else "") +
                                (if (ap.ssid.isBlank()) "<oculto>" else ap.ssid),
                            style = MaterialTheme.typography.bodyLarge,
                            maxLines = 1, overflow = TextOverflow.Ellipsis
                        )
                        Text(
                            "ch ${ap.ch} · ${ap.rssi} dBm · ${ap.enc} · ${ap.bssid}",
                            style = MaterialTheme.typography.bodySmall,
                            fontFamily = FontFamily.Monospace
                        )
                    }
                }
            }
        }

        OutlinedTextField(
            value = bssid,
            onValueChange = { bssid = it },
            label = { Text("BSSID objetivo (o tocá una red arriba)") },
            singleLine = true,
            modifier = Modifier.fillMaxWidth()
        )
        Button(onClick = { vm.wifiAllow(bssid) }, modifier = Modifier.fillMaxWidth()) {
            Text("Allow BSSID")
        }

        OutlinedTextField(
            value = ch,
            onValueChange = { ch = it },
            label = { Text("Canal (opcional)") },
            singleLine = true,
            modifier = Modifier.fillMaxWidth()
        )
        Button(
            onClick = { vm.toggleDeauth(bssid, ch) },
            enabled = bssid.isNotBlank(),
            modifier = Modifier.fillMaxWidth()
        ) {
            Text(if (deauth) "Detener Deauth" else "Iniciar Deauth")
        }

        OutlinedTextField(
            value = ssids,
            onValueChange = { ssids = it },
            label = { Text("SSIDs beacon (coma-separados)") },
            singleLine = true,
            modifier = Modifier.fillMaxWidth()
        )
        Button(
            onClick = { vm.toggleBeacon(ssids) },
            enabled = ssids.isNotBlank(),
            modifier = Modifier.fillMaxWidth()
        ) {
            Text(if (beacon) "Detener Beacon" else "Iniciar Beacon")
        }

        Button(onClick = { vm.toggleFlood() }, modifier = Modifier.fillMaxWidth()) {
            Text(if (flood) "Detener Beacon Flood" else "Beacon Flood (aleatorio)")
        }

        Button(onClick = { vm.toggleKarma() }, modifier = Modifier.fillMaxWidth()) {
            Text(if (karma) "Detener Karma/PineAP" else "Karma / PineAP")
        }
        Text(
            "Cosecha los SSIDs que piden los clientes cercanos (probe requests) + la MAC " +
                "del que los pidió. No son APs reales: son redes que buscan los teléfonos cerca.",
            style = MaterialTheme.typography.bodySmall
        )
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            OutlinedButton(onClick = { vm.requestKarmaList() }, modifier = Modifier.weight(1f)) {
                Text("Refrescar lista")
            }
            OutlinedButton(
                onClick = { vm.clearKarma() },
                enabled = karmaList.isNotEmpty(),
                modifier = Modifier.weight(1f)
            ) { Text("Limpiar") }
        }
        if (karmaList.isEmpty()) {
            Text(
                if (karma) "Cosechando… todavía sin probe requests." else "Sin SSIDs cosechados.",
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
        } else {
            Text("SSIDs cosechados (${karmaList.size})", style = MaterialTheme.typography.titleSmall)
            karmaList.forEach { k ->
                Card(Modifier.fillMaxWidth()) {
                    Column(Modifier.padding(8.dp)) {
                        Text(
                            if (k.ssid.isBlank()) "<vacío>" else k.ssid,
                            style = MaterialTheme.typography.bodyLarge,
                            maxLines = 1, overflow = TextOverflow.Ellipsis
                        )
                        Text(
                            "pedido por ${k.mac}",
                            style = MaterialTheme.typography.bodySmall,
                            fontFamily = FontFamily.Monospace
                        )
                    }
                }
            }
        }

        Text("Evil portal (rogue AP)", style = MaterialTheme.typography.titleSmall)
        OutlinedTextField(
            value = portalSsid,
            onValueChange = { portalSsid = it },
            label = { Text("SSID del portal (vacío = LAB-Free-WiFi)") },
            singleLine = true,
            modifier = Modifier.fillMaxWidth()
        )
        Button(onClick = { vm.togglePortal(portalSsid) }, modifier = Modifier.fillMaxWidth()) {
            Text(if (portal) "Detener Portal" else "Iniciar Evil Portal")
        }

        Text("Captura pcap (AP GhostTracker-PCAP)", style = MaterialTheme.typography.titleSmall)
        OutlinedTextField(
            value = pcapCh,
            onValueChange = { pcapCh = it },
            label = { Text("Canal pcap (opcional)") },
            singleLine = true,
            modifier = Modifier.fillMaxWidth()
        )
        Button(onClick = { vm.togglePcap(pcapCh) }, modifier = Modifier.fillMaxWidth()) {
            Text(if (pcap) "Detener Captura pcap" else "Iniciar Captura pcap")
        }

        Text("BLE spam (popups de emparejamiento)", style = MaterialTheme.typography.titleSmall)
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
            Switch(checked = spamNear, onCheckedChange = { spamNear = it })
            Spacer(Modifier.height(0.dp))
            Text(
                if (spamNear) "  Solo mi teléfono (baja potencia, ~10-20cm)"
                else "  Amplio (todos los BLE cerca)",
                style = MaterialTheme.typography.bodySmall
            )
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            OutlinedButton(onClick = { vm.bleSpam("apple", spamNear) }, modifier = Modifier.weight(1f)) { Text("Apple") }
            OutlinedButton(onClick = { vm.bleSpam("google", spamNear) }, modifier = Modifier.weight(1f)) { Text("Google") }
            OutlinedButton(onClick = { vm.bleSpam("win", spamNear) }, modifier = Modifier.weight(1f)) { Text("Win") }
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.bleSpam("all", spamNear) }, modifier = Modifier.weight(1f)) { Text("Spam ALL") }
            OutlinedButton(onClick = { vm.bleSpamStop() }, modifier = Modifier.weight(1f)) { Text("Detener") }
        }

        Text("BLE jammer (flood de advertising)", style = MaterialTheme.typography.titleSmall)
        Text(
            "Degrada scan/pairing BLE cercano. NO afecta audio Bluetooth Classic " +
                "(la mayoría de auriculares). No es jammer de RF real. Solo equipo propio.",
            style = MaterialTheme.typography.bodySmall
        )
        Button(
            onClick = { vm.toggleJam() },
            modifier = Modifier.fillMaxWidth(),
            colors = androidx.compose.material3.ButtonDefaults.buttonColors(
                containerColor = if (jam) MaterialTheme.colorScheme.error
                else MaterialTheme.colorScheme.primary
            )
        ) {
            Text(if (jam) "Detener BLE Jammer" else "Iniciar BLE Jammer")
        }

        Text("nRF24 jammer 2.4GHz (módulo externo)", style = MaterialTheme.typography.titleSmall)
        Text(
            "Jammer de portadora REAL: tira todo 2.4GHz cerca (BT audio, WiFi, BLE) " +
                "incluida ESTA conexión → se corta sola y el firmware la auto-detiene a los 15s. " +
                "Requiere el nRF24 cableado. Operar jammers suele ser ilegal: solo banco aislado.",
            style = MaterialTheme.typography.bodySmall
        )
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            OutlinedButton(onClick = { vm.rf24Test() }, modifier = Modifier.weight(1f)) { Text("Detectar nRF24") }
            Button(
                onClick = { vm.rf24Jam(15) }, modifier = Modifier.weight(1f),
                colors = androidx.compose.material3.ButtonDefaults.buttonColors(
                    containerColor = MaterialTheme.colorScheme.error
                )
            ) { Text("nRF24 Jam 15s") }
        }
    }
}

private fun prefixColor(line: String): Color = when {
    line.startsWith("OK|") -> Color(0xFF5BC0BE)
    line.startsWith("ERR|") -> Color(0xFFFF6B6B)
    line.startsWith("EVT|") -> Color(0xFFFFD166)
    line.startsWith("AP|") -> Color(0xFF8FB8FF)
    line.startsWith("BLE|") -> Color(0xFFC792EA)
    line.startsWith("LORAPKT|") || line.startsWith("LSPEC|") -> Color(0xFFFFA94D)
    line.startsWith("WARDRIVE|") -> Color(0xFF80ED99)
    line.startsWith("TRACK|") -> Color(0xFFFF6B6B)
    line.startsWith("PROBE|") || line.startsWith("STA|") || line.startsWith("SNIFF|") -> Color(0xFF8FB8FF)
    line.startsWith("PORTAL|") || line.startsWith("KARMA+|") -> Color(0xFFFFD166)
    line.startsWith("MESH|") -> Color(0xFF80ED99)
    line.startsWith("NMEA|") || line.startsWith("GPS|") -> Color(0xFF9AA5B1)
    line.startsWith("> ") -> Color(0xFFBFC7D5)
    else -> Color(0xFFE0E0E0)
}

@Composable
private fun WardriveScreen(vm: GhostViewModel) {
    val ctx = LocalContext.current
    val wardriving by vm.wardriving.collectAsStateWithLifecycle()
    val rows by vm.wardriveList.collectAsStateWithLifecycle()
    val connState by vm.connectionState.collectAsStateWithLifecycle()
    val connected = connState == ConnectionState.CONNECTED
    val withFix = rows.count { it.hasFix }

    val kmlLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.CreateDocument("application/vnd.google-earth.kml+xml")
    ) { uri ->
        if (uri != null) runCatching {
            ctx.contentResolver.openOutputStream(uri)?.use { it.write(vm.buildKml().toByteArray()) }
        }.onSuccess { vm.localLog("KML exportado ($withFix APs)") }
         .onFailure { vm.localLog("Error KML: ${it.message}") }
    }
    val csvLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.CreateDocument("text/csv")
    ) { uri ->
        if (uri != null) runCatching {
            ctx.contentResolver.openOutputStream(uri)?.use { it.write(vm.buildWigleCsv().toByteArray()) }
        }.onSuccess { vm.localLog("CSV exportado ($withFix APs)") }
         .onFailure { vm.localLog("Error CSV: ${it.message}") }
    }

    Column(Modifier.fillMaxSize().padding(16.dp)) {
        Text("Wardriving", fontSize = 20.sp, fontWeight = FontWeight.Bold)
        Spacer(Modifier.height(4.dp))
        Text("APs: ${rows.size}   ·   con GPS: $withFix",
            color = MaterialTheme.colorScheme.onSurfaceVariant)
        Spacer(Modifier.height(12.dp))

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(
                onClick = { vm.toggleWardrive() },
                enabled = connected,
                modifier = Modifier.weight(1f)
            ) { Text(if (wardriving) "Detener" else "Iniciar") }
            OutlinedButton(
                onClick = { vm.clearWardrive() },
                modifier = Modifier.weight(1f)
            ) { Text("Limpiar") }
        }
        Spacer(Modifier.height(8.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(
                onClick = { kmlLauncher.launch("wardrive_${System.currentTimeMillis()}.kml") },
                enabled = withFix > 0,
                modifier = Modifier.weight(1f)
            ) { Text("Exportar KML") }
            OutlinedButton(
                onClick = { csvLauncher.launch("wardrive_${System.currentTimeMillis()}.csv") },
                enabled = withFix > 0,
                modifier = Modifier.weight(1f)
            ) { Text("CSV (WiGLE)") }
        }
        Spacer(Modifier.height(4.dp))
        Text("El KML se abre en Google Earth / Maps. Necesita fix GPS (cielo abierto).",
            fontSize = 12.sp, color = MaterialTheme.colorScheme.onSurfaceVariant)
        Spacer(Modifier.height(12.dp))

        if (rows.isEmpty()) {
            Text("Sin capturas todavía. Conectá, iniciá wardrive y salí a la calle.",
                color = MaterialTheme.colorScheme.onSurfaceVariant)
        } else {
            LazyColumn(Modifier.fillMaxSize()) {
                items(rows) { r ->
                    Card(
                        Modifier.fillMaxWidth().padding(vertical = 3.dp),
                        colors = CardDefaults.cardColors(
                            containerColor = if (r.hasFix)
                                MaterialTheme.colorScheme.surfaceVariant
                            else MaterialTheme.colorScheme.surface
                        )
                    ) {
                        Column(Modifier.padding(10.dp)) {
                            Text(r.ssid.ifBlank { "(oculto)" },
                                fontWeight = FontWeight.Bold,
                                maxLines = 1, overflow = TextOverflow.Ellipsis)
                            Text("${r.bssid}  ·  ch ${r.ch}  ·  ${r.rssi} dBm",
                                fontSize = 12.sp, fontFamily = FontFamily.Monospace,
                                color = MaterialTheme.colorScheme.onSurfaceVariant)
                            Text(
                                if (r.hasFix) "📍 ${r.lat}, ${r.lon}" else "sin fix GPS",
                                fontSize = 12.sp,
                                color = if (r.hasFix) Color(0xFF80ED99) else Color(0xFFB0778A)
                            )
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun PcapScreen(vm: GhostViewModel) {
    val ctx = LocalContext.current
    val connState by vm.connectionState.collectAsStateWithLifecycle()
    val connected = connState == ConnectionState.CONNECTED
    val running by vm.pcap.running.collectAsStateWithLifecycle()
    val status by vm.pcap.status.collectAsStateWithLifecycle()
    val packets by vm.pcap.packets.collectAsStateWithLifecycle()
    val bytes by vm.pcap.bytes.collectAsStateWithLifecycle()
    val pps by vm.pcap.pps.collectAsStateWithLifecycle()
    val elapsed by vm.pcap.elapsed.collectAsStateWithLifecycle()
    val recent by vm.pcap.recent.collectAsStateWithLifecycle()
    val eapol by vm.pcap.eapol.collectAsStateWithLifecycle()
    val hsAps by vm.pcap.handshakeAps.collectAsStateWithLifecycle()
    var ch by rememberSaveable { mutableIntStateOf(1) }
    var hsMode by rememberSaveable { mutableStateOf(false) }

    val saveLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.CreateDocument("application/vnd.tcpdump.pcap")
    ) { uri ->
        val f = vm.pcap.file
        if (uri != null && f != null && f.exists()) runCatching {
            ctx.contentResolver.openOutputStream(uri)?.use { os -> f.inputStream().use { it.copyTo(os) } }
        }.onSuccess { vm.localLog("pcap guardado") }
         .onFailure { vm.localLog("Error pcap: ${it.message}") }
    }

    Column(Modifier.fillMaxSize().padding(16.dp)) {
        // Selector de modo (dos ataques distintos)
        Row(
            Modifier.fillMaxWidth().clip(RoundedCornerShape(12.dp))
                .background(MaterialTheme.colorScheme.surfaceVariant).padding(4.dp),
            horizontalArrangement = Arrangement.spacedBy(4.dp)
        ) {
            SegBtn("Captura total", !hsMode, Modifier.weight(1f), enabled = !running) { hsMode = false }
            SegBtn("Handshakes 🔑", hsMode, Modifier.weight(1f), enabled = !running) { hsMode = true }
        }
        Spacer(Modifier.height(10.dp))
        Text(
            if (hsMode) "Captura solo EAPOL (4-way) + beacons. pcap chico, listo para crackear."
            else "Captura todo el 802.11 del canal en formato pcap.",
            fontSize = 12.sp, color = MaterialTheme.colorScheme.onSurfaceVariant
        )
        Spacer(Modifier.height(12.dp))

        // Canal
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            listOf(1, 6, 11).forEach { c ->
                val sel = ch == c
                if (sel) Button(onClick = { ch = c }, enabled = !running, modifier = Modifier.weight(1f)) { Text("Ch $c") }
                else OutlinedButton(onClick = { ch = c }, enabled = !running, modifier = Modifier.weight(1f)) { Text("Ch $c") }
            }
        }
        Spacer(Modifier.height(12.dp))

        // Start / Stop + guardar
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(
                onClick = {
                    if (running) { if (hsMode) vm.stopHandshake() else vm.stopPcap() }
                    else { if (hsMode) vm.startHandshake(ch) else vm.startPcap(ch) }
                },
                enabled = connected || running,
                modifier = Modifier.weight(1f),
                colors = if (running) ButtonDefaults.buttonColors(
                    containerColor = MaterialTheme.colorScheme.error) else ButtonDefaults.buttonColors()
            ) { Text(if (running) "Detener" else if (hsMode) "Capturar handshakes" else "Iniciar captura") }
            OutlinedButton(
                onClick = { saveLauncher.launch((if (hsMode) "handshake_" else "captura_") + "${System.currentTimeMillis()}.pcap") },
                enabled = packets > 0,
                modifier = Modifier.weight(1f)
            ) { Text("Guardar .pcap") }
        }
        Spacer(Modifier.height(10.dp))

        // Estado
        Card(Modifier.fillMaxWidth(), colors = CardDefaults.cardColors(
            containerColor = if (running) MaterialTheme.colorScheme.primaryContainer
                             else MaterialTheme.colorScheme.surfaceVariant)) {
            Row(Modifier.padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
                Text(if (running) "●" else "○",
                    color = if (running) MaterialTheme.colorScheme.primary
                            else MaterialTheme.colorScheme.onSurfaceVariant, fontSize = 18.sp)
                Spacer(Modifier.width(8.dp))
                Text(status, fontSize = 13.sp)
            }
        }
        Spacer(Modifier.height(10.dp))

        // Tiles
        if (hsMode) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                StatTile("EAPOL 🔑", eapol.toString(), Modifier.weight(1f), accent = true)
                StatTile("APs", hsAps.size.toString(), Modifier.weight(1f))
                StatTile("Tiempo", "${elapsed}s", Modifier.weight(1f))
            }
        } else {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                StatTile("Paquetes", packets.toString(), Modifier.weight(1f))
                StatTile("pkt/s", pps.toString(), Modifier.weight(1f))
            }
            Spacer(Modifier.height(8.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                StatTile("Tamaño", humanBytes(bytes), Modifier.weight(1f))
                StatTile("Tiempo", "${elapsed}s", Modifier.weight(1f))
            }
        }
        Spacer(Modifier.height(12.dp))

        if (hsMode) {
            Text("APs con handshake capturado", fontSize = 14.sp, fontWeight = FontWeight.Bold)
            Spacer(Modifier.height(4.dp))
            if (hsAps.isEmpty()) {
                Text("Sin EAPOL aún. Tip: deauth al objetivo (pestaña Ofensivo) para forzar la reconexión.",
                    color = MaterialTheme.colorScheme.onSurfaceVariant, fontSize = 13.sp)
            } else {
                LazyColumn(Modifier.weight(1f)) {
                    items(hsAps) { (bssid, n) ->
                        Card(Modifier.fillMaxWidth().padding(vertical = 3.dp)) {
                            Row(Modifier.padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
                                Text("🔑", fontSize = 18.sp)
                                Spacer(Modifier.width(10.dp))
                                Text(bssid, fontFamily = FontFamily.Monospace, fontSize = 13.sp,
                                    modifier = Modifier.weight(1f))
                                Text("$n EAPOL", color = Ghost.Amber, fontSize = 13.sp,
                                    fontWeight = FontWeight.Bold)
                            }
                        }
                    }
                }
                Text("Guardá el .pcap y corré: hcxpcapngtool -o hs.22000 handshake.pcap  →  hashcat -m 22000",
                    fontSize = 11.sp, fontFamily = FontFamily.Monospace,
                    color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        } else {
            Text("Frames recientes", fontSize = 14.sp, fontWeight = FontWeight.Bold)
            Spacer(Modifier.height(4.dp))
            if (recent.isEmpty()) {
                Text("Esperando tráfico…", color = MaterialTheme.colorScheme.onSurfaceVariant, fontSize = 13.sp)
            } else {
                LazyColumn(Modifier.fillMaxSize()) {
                    items(recent) { fr ->
                        Row(Modifier.fillMaxWidth().padding(vertical = 2.dp)) {
                            Text(fr.type, color = frameColor(fr.type), fontFamily = FontFamily.Monospace,
                                fontSize = 12.sp, modifier = Modifier.width(96.dp))
                            Text(fr.src, fontFamily = FontFamily.Monospace, fontSize = 12.sp,
                                color = MaterialTheme.colorScheme.onSurfaceVariant, modifier = Modifier.weight(1f),
                                maxLines = 1, overflow = TextOverflow.Ellipsis)
                            Text("${fr.len}B", fontFamily = FontFamily.Monospace, fontSize = 12.sp)
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun SegBtn(label: String, selected: Boolean, modifier: Modifier = Modifier,
                   enabled: Boolean = true, onClick: () -> Unit) {
    Box(
        modifier
            .clip(RoundedCornerShape(9.dp))
            .background(if (selected) MaterialTheme.colorScheme.primary else Color.Transparent)
            .clickable(enabled = enabled) { onClick() }
            .padding(vertical = 10.dp),
        contentAlignment = Alignment.Center
    ) {
        Text(label, fontSize = 13.sp, fontWeight = if (selected) FontWeight.Bold else FontWeight.Normal,
            color = if (selected) MaterialTheme.colorScheme.onPrimary else MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

@Composable
private fun StatTile(label: String, value: String, modifier: Modifier = Modifier, accent: Boolean = false) {
    Card(modifier, colors = CardDefaults.cardColors(
        containerColor = if (accent) MaterialTheme.colorScheme.primaryContainer
                         else MaterialTheme.colorScheme.surfaceVariant)) {
        Column(Modifier.padding(12.dp)) {
            Text(label, fontSize = 12.sp, color = MaterialTheme.colorScheme.onSurfaceVariant)
            Text(value, fontSize = 22.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace,
                color = if (accent) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurface,
                maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
    }
}

private fun humanBytes(b: Long): String = when {
    b >= 1_000_000 -> "%.1f MB".format(b / 1_000_000.0)
    b >= 1_000 -> "%.1f KB".format(b / 1_000.0)
    else -> "$b B"
}

private fun frameColor(type: String): Color = when {
    type.startsWith("EAPOL") -> Ghost.Amber
    type.startsWith("Deauth") || type.startsWith("Disassoc") -> Color(0xFFFF7A90)
    type.startsWith("Beacon") -> Color(0xFF80ED99)
    type.startsWith("Probe") -> Color(0xFF59B2FF)
    type.startsWith("Auth") || type.startsWith("Assoc") -> Color(0xFFFFB86B)
    type.contains("Data") -> Color(0xFFBFC7D5)
    else -> Color(0xFF9AA5B1)
}
