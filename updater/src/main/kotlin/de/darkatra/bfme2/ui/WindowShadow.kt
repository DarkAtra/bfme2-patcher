package de.darkatra.bfme2.ui

import com.sun.jna.Native
import com.sun.jna.platform.win32.User32
import com.sun.jna.platform.win32.WinDef.HWND
import com.sun.jna.platform.win32.WinUser
import de.darkatra.bfme2.LOGGER
import java.awt.Color
import java.awt.Frame
import java.awt.Graphics
import java.awt.Graphics2D
import java.awt.RenderingHints
import java.awt.Window
import java.awt.event.ComponentAdapter
import java.awt.event.ComponentEvent
import java.awt.event.WindowAdapter
import java.awt.event.WindowEvent
import java.awt.geom.RoundRectangle2D
import java.awt.image.BufferedImage
import java.util.logging.Level
import javax.swing.JPanel
import javax.swing.JWindow
import kotlin.math.ceil
import kotlin.math.exp
import kotlin.math.roundToInt

private const val WS_EX_TOOLWINDOW = 0x00000080
private const val WS_EX_NOACTIVATE = 0x08000000

// the blur is computed at a fraction of the screen resolution, it is smooth enough to be scaled up
private const val SHADOW_DOWNSCALE = 4

internal data class WindowShadowStyle(
    val margin: Int,
    val cornerRadius: Int,
    val blurRadius: Int,
    val offsetY: Int,
    val opacity: Float,
)

// a shadow inside the transparent window would need a margin around the content, and Windows sends clicks on that margin
// to the updater instead of the windows behind it, so the shadow lives in a separate window that clicks pass through
internal class WindowShadow private constructor(
    private val owner: Window,
    private val style: WindowShadowStyle,
) {

    private val shadowWindow = JWindow().apply {
        focusableWindowState = false
        isAutoRequestFocus = false
        background = Color(0, 0, 0, 0)
        contentPane = ShadowPanel(style)
    }

    private val componentListener = object : ComponentAdapter() {
        override fun componentMoved(e: ComponentEvent) {
            updateBounds()
        }

        override fun componentResized(e: ComponentEvent) {
            updateBounds()
        }

        override fun componentShown(e: ComponentEvent) {
            updateVisibility()
        }

        override fun componentHidden(e: ComponentEvent) {
            updateVisibility()
        }
    }

    private val windowListener = object : WindowAdapter() {
        override fun windowIconified(e: WindowEvent) {
            updateVisibility()
        }

        override fun windowDeiconified(e: WindowEvent) {
            updateVisibility()
        }

        override fun windowActivated(e: WindowEvent) {
            placeBelowOwner()
        }
    }

    private fun attach() {
        owner.addComponentListener(componentListener)
        owner.addWindowListener(windowListener)
        updateVisibility()
    }

    fun dispose() {
        owner.removeComponentListener(componentListener)
        owner.removeWindowListener(windowListener)
        shadowWindow.dispose()
    }

    private fun updateBounds() {
        shadowWindow.setBounds(
            owner.x - style.margin,
            owner.y - style.margin,
            owner.width + 2 * style.margin,
            owner.height + 2 * style.margin,
        )
    }

    private fun updateVisibility() {
        val minimized = owner is Frame && owner.extendedState and Frame.ICONIFIED != 0
        val ownerVisible = owner.isShowing && !minimized
        if (ownerVisible == shadowWindow.isVisible) {
            return
        }
        if (ownerVisible) {
            updateBounds()
            shadowWindow.isVisible = true
            makeClickThrough()
            placeBelowOwner()
        } else {
            shadowWindow.isVisible = false
        }
    }

    private fun makeClickThrough() {
        val hwnd = HWND(Native.getWindowPointer(shadowWindow))
        val exStyle = User32.INSTANCE.GetWindowLong(hwnd, WinUser.GWL_EXSTYLE)
        User32.INSTANCE.SetWindowLong(
            hwnd,
            WinUser.GWL_EXSTYLE,
            exStyle or WinUser.WS_EX_LAYERED or WinUser.WS_EX_TRANSPARENT or WS_EX_TOOLWINDOW or WS_EX_NOACTIVATE,
        )
    }

    private fun placeBelowOwner() {
        if (!shadowWindow.isVisible) {
            return
        }
        User32.INSTANCE.SetWindowPos(
            HWND(Native.getWindowPointer(shadowWindow)),
            HWND(Native.getWindowPointer(owner)),
            0,
            0,
            0,
            0,
            WinUser.SWP_NOMOVE or WinUser.SWP_NOSIZE or WinUser.SWP_NOACTIVATE,
        )
    }

    companion object {

        fun attach(owner: Window, style: WindowShadowStyle): WindowShadow? {
            return try {
                WindowShadow(owner, style).also { it.attach() }
            } catch (e: Exception) {
                LOGGER.log(Level.WARNING, "Could not create the window shadow: ${e.message}", e)
                null
            } catch (e: LinkageError) {
                LOGGER.log(Level.WARNING, "Could not create the window shadow: ${e.message}", e)
                null
            }
        }
    }
}

private class ShadowPanel(
    private val style: WindowShadowStyle,
) : JPanel() {

    private var image: BufferedImage? = null
    private var imageKey: Triple<Int, Int, Double>? = null

    init {
        isOpaque = false
    }

    override fun paintComponent(graphics: Graphics) {
        val graphics2D = graphics as Graphics2D
        val scale = graphics2D.transform.scaleX
        val key = Triple(width, height, scale)
        if (image == null || imageKey != key) {
            image = createWindowShadowImage(width, height, scale, style)
            imageKey = key
        }
        graphics2D.setRenderingHint(RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR)
        graphics2D.drawImage(image, 0, 0, width, height, null)
    }
}

internal fun createWindowShadowImage(width: Int, height: Int, scale: Double, style: WindowShadowStyle): BufferedImage {

    val pixelScale = scale / SHADOW_DOWNSCALE
    val image = BufferedImage(
        ceil(width * pixelScale).toInt().coerceAtLeast(1),
        ceil(height * pixelScale).toInt().coerceAtLeast(1),
        BufferedImage.TYPE_INT_ARGB,
    )

    val graphics = image.createGraphics()
    graphics.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON)
    graphics.scale(pixelScale, pixelScale)
    graphics.color = Color(0f, 0f, 0f, style.opacity)
    graphics.fill(
        RoundRectangle2D.Double(
            style.margin.toDouble(),
            (style.margin + style.offsetY).toDouble(),
            (width - 2 * style.margin).toDouble(),
            (height - 2 * style.margin).toDouble(),
            2.0 * style.cornerRadius,
            2.0 * style.cornerRadius,
        )
    )
    graphics.dispose()

    blurAlpha(image, sigma = (style.blurRadius * pixelScale / 2).coerceAtLeast(0.5))
    return image
}

private fun blurAlpha(image: BufferedImage, sigma: Double) {

    val width = image.width
    val height = image.height
    val kernel = gaussianKernel(sigma)
    val radius = kernel.size / 2

    val source = FloatArray(width * height) { index ->
        ((image.getRGB(index % width, index / width) ushr 24) and 0xff).toFloat()
    }
    val horizontal = FloatArray(width * height)
    for (y in 0 until height) {
        for (x in 0 until width) {
            var sum = 0f
            for (k in kernel.indices) {
                val sampleX = x + k - radius
                if (sampleX in 0 until width) {
                    sum += source[y * width + sampleX] * kernel[k]
                }
            }
            horizontal[y * width + x] = sum
        }
    }
    for (y in 0 until height) {
        for (x in 0 until width) {
            var sum = 0f
            for (k in kernel.indices) {
                val sampleY = y + k - radius
                if (sampleY in 0 until height) {
                    sum += horizontal[sampleY * width + x] * kernel[k]
                }
            }
            image.setRGB(x, y, sum.roundToInt().coerceIn(0, 255) shl 24)
        }
    }
}

private fun gaussianKernel(sigma: Double): FloatArray {
    val radius = (sigma * 3).roundToInt()
    val weights = FloatArray(2 * radius + 1) { index ->
        val distance = index - radius
        exp(-(distance * distance) / (2 * sigma * sigma)).toFloat()
    }
    val sum = weights.sum()
    return FloatArray(weights.size) { index -> weights[index] / sum }
}
