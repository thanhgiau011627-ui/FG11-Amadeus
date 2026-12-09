package com.example

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.example.ai.configureAppCheck
import com.example.auth.authStateFlow
import com.example.ui.screens.AuthScreen
import com.example.ui.screens.GameShell
import com.example.ui.theme.AmadeusOSTheme
import com.google.firebase.auth.FirebaseAuth

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)

        // MUST execute before setContent, ViewModels, or Firebase AI / Firestore calls.
        configureAppCheck(this, intent)

        setContent {
            AmadeusOSTheme {
                val currentUser by FirebaseAuth.getInstance().authStateFlow()
                    .collectAsStateWithLifecycle(initialValue = FirebaseAuth.getInstance().currentUser)

                val user = currentUser
                if (user == null) {
                    AuthScreen(onAuthSuccess = {})
                } else {
                    key(user.uid) {
                        GameShell(
                            currentUserId = user.uid,
                            initialDisplayName = user.displayName
                        )
                    }
                }
            }
        }
    }
}
