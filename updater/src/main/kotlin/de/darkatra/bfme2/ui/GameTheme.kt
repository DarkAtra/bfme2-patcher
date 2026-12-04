package de.darkatra.bfme2.ui

import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.input.InputMode
import androidx.compose.ui.platform.LocalInputModeManager
import androidx.compose.ui.text.ExperimentalTextApi
import androidx.compose.ui.text.FontHinting
import androidx.compose.ui.text.FontRasterizationSettings
import androidx.compose.ui.text.FontSmoothing
import androidx.compose.ui.text.PlatformParagraphStyle
import androidx.compose.ui.text.PlatformTextStyle
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp
import de.darkatra.bfme2.updater.generated.resources.Res
import de.darkatra.bfme2.updater.generated.resources.Marcellus
import org.jetbrains.compose.resources.Font

@Composable
internal fun gameFontFamily(): FontFamily {
    return FontFamily(Font(Res.font.Marcellus))
}

// hinting snaps the outlines of the decorative font to the pixel grid, which makes its edges look rough
@OptIn(ExperimentalTextApi::class)
internal val smoothTextPlatformStyle: PlatformTextStyle by lazy {
    PlatformTextStyle(
        spanStyle = null,
        paragraphStyle = PlatformParagraphStyle(
            fontRasterizationSettings = FontRasterizationSettings(
                smoothing = FontSmoothing.AntiAlias,
                hinting = FontHinting.None,
                subpixelPositioning = true,
                autoHintingForced = false,
            )
        ),
    )
}

// a click focuses a component as well, the focus is only worth showing while the user works with the keyboard
@Composable
internal fun isFocusVisible(focused: Boolean): Boolean {
    return focused && LocalInputModeManager.current.inputMode == InputMode.Keyboard
}

internal fun panelTextColor(tint: Color): Color {
    return lerp(Color.White, tint.copy(alpha = 1f), 0.2f)
}

internal fun panelTitleColor(tint: Color): Color {
    return lerp(Color.White, tint.copy(alpha = 1f), 0.45f)
}

@Composable
internal fun panelTitleTextStyle(tint: Color): TextStyle {
    return TextStyle(
        color = panelTitleColor(tint),
        fontFamily = gameFontFamily(),
        fontSize = 16.sp,
        fontWeight = FontWeight.W400,
        platformStyle = smoothTextPlatformStyle,
    )
}

@Composable
internal fun panelTextStyle(tint: Color): TextStyle {
    return TextStyle(
        color = panelTextColor(tint),
        fontFamily = gameFontFamily(),
        fontSize = 14.sp,
        lineHeight = 20.sp,
        platformStyle = smoothTextPlatformStyle,
    )
}
