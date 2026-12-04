package de.darkatra.bfme2.ui

import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

@Composable
fun ConfirmationDialog(
    title: String,
    text: String,
    tint: Color,
    onConfirm: () -> Unit,
    onDismiss: () -> Unit
) {
    GameDialog(
        title = title,
        text = text,
        tint = tint,
    ) {
        GameDialogButton(text = "Yes", tint = tint, onClick = onConfirm)
        GameDialogButton(text = "No", tint = tint, onClick = onDismiss)
    }
}
