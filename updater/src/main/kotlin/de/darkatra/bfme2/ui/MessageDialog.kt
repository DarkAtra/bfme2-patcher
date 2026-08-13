package de.darkatra.bfme2.ui

import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

@Composable
fun MessageDialog(
    title: String,
    text: String,
    tint: Color,
    onConfirm: () -> Unit,
) {
    GameDialog(
        title = title,
        text = text,
        tint = tint,
    ) {
        GameDialogButton(text = "Ok", tint = tint, onClick = onConfirm)
    }
}
