package de.darkatra.bfme2.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp

@Composable
fun BoxScope.UpdaterViewLayout(
    menuBarSlot: @Composable () -> Unit,
    statusSlot: @Composable () -> Unit,
    progressBarSlot: @Composable ColumnScope.() -> Unit,
    leftButtonSlot: @Composable RowScope.() -> Unit,
    rightButtonSlot: @Composable RowScope.() -> Unit
) {

    Column(modifier = Modifier.fillMaxWidth().align(Alignment.TopCenter)) {

        menuBarSlot()

        Box(modifier = Modifier.align(Alignment.End).padding(end = 4.dp)) {
            statusSlot()
        }
    }

    Column(
        verticalArrangement = Arrangement.spacedBy(8.dp),
        modifier = Modifier
            .fillMaxWidth()
            .align(Alignment.BottomCenter)
            .background(
                Brush.verticalGradient(
                    0f to Color.Transparent,
                    1f to Color.Black.copy(alpha = 0.8f),
                )
            )
            .padding(start = 16.dp, top = 48.dp, end = 16.dp, bottom = 16.dp)
    ) {

        progressBarSlot()

        Row(
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            modifier = Modifier.fillMaxWidth(),
        ) {

            leftButtonSlot()

            rightButtonSlot()
        }
    }
}
