package de.darkatra.bfme2.ui

import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.unit.dp
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.checkbox
import de.darkatra.bfme2.updater.generated.resources.checkbox_checked
import org.jetbrains.compose.resources.painterResource

@Composable
fun GameCheckbox(
    checked: Boolean,
    tint: Color,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
) {

    val color = lerp(Color.White, tint.copy(alpha = 1f), 0.3f)

    Image(
        painter = when (checked) {
            true -> painterResource(Res.drawable.checkbox_checked)
            false -> painterResource(Res.drawable.checkbox)
        },
        contentDescription = null,
        colorFilter = ColorFilter.tint(color, BlendMode.Modulate),
        alpha = when (enabled) {
            true -> 1f
            false -> 0.5f
        },
        modifier = modifier.size(18.dp),
    )
}
