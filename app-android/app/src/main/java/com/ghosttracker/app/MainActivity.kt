package com.ghosttracker.app

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.viewModels
import com.ghosttracker.app.ui.AppRoot
import com.ghosttracker.app.ui.GhostTrackerTheme
import com.ghosttracker.app.vm.GhostViewModel

class MainActivity : ComponentActivity() {

    private val vm: GhostViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            GhostTrackerTheme {
                AppRoot(vm)
            }
        }
    }
}
