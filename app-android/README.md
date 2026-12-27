# GhostTracker — App Android (control BLE)

App nativa Kotlin (Jetpack Compose, Material 3) que controla la Heltec Wireless Tracker
por **BLE / Nordic UART Service**. Implementa el protocolo de [`../docs/PROTOCOL.md`](../docs/PROTOCOL.md).

## Estado
- ✅ **Compila** (`BUILD SUCCESSFUL`), APK debug generado.
- ⏳ **No probada en teléfono real todavía** (se hizo con el equipo del usuario bloqueado, sin teléfono conectado). El end-to-end en el teléfono Android de pruebas queda por validar.

## Requisitos
- JDK 17, Android SDK. minSdk 26, targetSdk 34 (compileSdk 35; para 34 exacto instalar `platforms;android-34` y cambiar `compileSdk`).

## Compilar
```bash
cd app-android
./gradlew assembleDebug
# APK: app/build/outputs/apk/debug/app-debug.apk
```

## Instalar en el teléfono Android de pruebas
1. Activá **Depuración USB** (Ajustes → Sistema → Opciones de desarrollador) o usá "instalar desde APK".
2. Por ADB: `adb install -r app/build/outputs/apk/debug/app-debug.apk`
   o pasá el APK al teléfono e instalalo (permitir orígenes desconocidos).
3. Al abrir, aceptá permisos de **Bluetooth** (Android 12+: Dispositivos cercanos) / ubicación.

## Pantallas
1. **Conexión**: busca y conecta al dispositivo "GhostTracker".
2. **Consola**: log en vivo (color por prefijo) + input de comandos crudos.
3. **Rápidos**: WiFi/BLE scan, LoRa RSSI/Sniff, GPS, Wardrive con listas parseadas.
4. **Ofensivo**: allow BSSID + deauth/beacon (con advertencia legal). Solo red propia.

## Arquitectura
- `ble/BleManager.kt`: scan/connect/GATT, MTU 247, notify (CCCD), cola de escritura + fragmentación, buffer con split por `\n`, auto-reconexión.
- `vm/GhostViewModel.kt`: estado, parseo de `AP|`/`BLE|`, toggles.
- `ui/App.kt`, `MainActivity.kt`: Compose + NavigationBar + permisos runtime.

## Pendiente
- Validar end-to-end con la placa real.
- Spam BLE, guardado/export de wardriving, ícono propio, build release firmado.
