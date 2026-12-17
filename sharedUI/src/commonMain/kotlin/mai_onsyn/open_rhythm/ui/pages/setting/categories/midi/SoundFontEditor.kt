package mai_onsyn.open_rhythm.ui.pages.setting.categories.midi

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.unit.dp
import co.touchlab.kermit.Logger
import io.github.vinceglb.filekit.FileKit
import io.github.vinceglb.filekit.absolutePath
import io.github.vinceglb.filekit.exists
import io.github.vinceglb.filekit.extension
import io.github.vinceglb.filekit.path
import kotlinx.coroutines.launch
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.bridge.pickFileWithPermission
import mai_onsyn.open_rhythm.ui.icons.ic_add
import mai_onsyn.open_rhythm.ui.icons.ic_edit_square
import mai_onsyn.open_rhythm.ui.icons.ic_remove
import mai_onsyn.open_rhythm.ui.icons.ic_reorder
import mai_onsyn.open_rhythm.ui.modules.PrimaryOperationButton
import mai_onsyn.open_rhythm.ui.modules.dialog.ConfirmDialog
import sh.calvin.reorderable.ReorderableItem
import sh.calvin.reorderable.rememberReorderableLazyListState

@Composable
fun SoundFontEditor(
    initial: List<String>,
    onApply: (List<String>) -> Unit,
    onCancel: () -> Unit,
    title: String = ""
) {
    val list = remember { mutableStateListOf<String>().apply { addAll(initial) } }

    val colorScheme = MaterialTheme.colorScheme
    val scope = rememberCoroutineScope()
    Column(
        modifier = Modifier
            .widthIn(max = 580.dp)
//            .heightIn(max = 480.dp)
    ) {
        Text(
            text = title,
            style = MaterialTheme.typography.titleLarge,
            modifier = Modifier.padding(horizontal = 24.dp, vertical = 16.dp)
        )

        HorizontalDivider()

        if (list.isEmpty()) {
            Box(
                modifier = Modifier.width(280.dp).height(120.dp),
                contentAlignment = Alignment.Center
            ) {
                Text(
                    text = "Click \" + \" to add a soundfont",
                    style = MaterialTheme.typography.bodyMedium,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
            }
        } else {
            val hapticFeedback = LocalHapticFeedback.current
            val listState = rememberLazyListState()
            val reorderableLazyListState = rememberReorderableLazyListState(listState) { from, to ->
                if (from.index > to.index) {
                    val tmp = list.removeAt(from.index)
                    list.add(to.index, tmp)
                } else {
                    val tmp = list.removeAt(to.index)
                    list.add(from.index, tmp)
                }
                hapticFeedback.performHapticFeedback(HapticFeedbackType.SegmentFrequentTick)
            }
            LazyColumn(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(vertical = 8.dp, horizontal = 16.dp)
                    .heightIn(max = 320.dp),
                contentPadding = PaddingValues(vertical = 4.dp),
                state = listState
            ) {
                itemsIndexed(items = list, key = { _, item -> item }) { index, path ->
                    ReorderableItem(reorderableLazyListState, key = path) {
                        Surface(
                            onClick = {},
                            shape = MaterialTheme.shapes.medium,
                            color = MaterialTheme.colorScheme.surfaceContainerHigh
                        ) {
                            Row(
                                verticalAlignment = Alignment.CenterVertically,
                                modifier = Modifier
                                    .padding(8.dp)
                            ) {
                                Box(
                                    modifier = Modifier
                                        .draggableHandle()
                                        .padding(8.dp)
                                ) {
                                    Icon(
                                        imageVector = ic_reorder,
                                        contentDescription = path,
                                        modifier = Modifier.size(24.dp),
                                        tint = colorScheme.onSurfaceVariant
                                    )
                                }
                                Spacer(Modifier.width(16.dp))
                                Text(
                                    text = path,
                                    style = MaterialTheme.typography.bodyMedium
                                )
                                Spacer(Modifier.weight(1f))
                                IconButton(
                                    onClick = { list.removeAt(index) },
                                    shape = CircleShape,
                                    modifier = Modifier.pointerHoverIcon(PointerIcon.Hand)
                                ) {
                                    Icon(
                                        imageVector = ic_remove,
                                        contentDescription = "remove",
                                        tint = MaterialTheme.colorScheme.onSurfaceVariant,
                                        modifier = Modifier.size(16.dp)
                                    )
                                }
                            }
                        }
                    }
                }
            }
        }

        HorizontalDivider()

        var showErrorDialog by remember { mutableStateOf(false) }
        var errorMessage by remember { mutableStateOf<String?>(null) }

        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 24.dp, vertical = 16.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            IconButton(
                onClick = {
                    scope.launch {
                        val file = FileKit.pickFileWithPermission() ?: return@launch

                        if (!file.exists() || file.extension !in listOf("sfz", "sf2")) {
                            showErrorDialog = true
                            errorMessage = "${file.path} is not a valid soundfont file"
                        }

                        list.add(file.absolutePath())
                    }
                },
                shape = CircleShape,
                modifier = Modifier.pointerHoverIcon(PointerIcon.Hand)
            ) {
                Icon(
                    imageVector = ic_add,
                    contentDescription = "add",
                    tint = MaterialTheme.colorScheme.onSurfaceVariant,
                    modifier = Modifier.size(16.dp)
                )
            }
            Spacer(Modifier.weight(1f))

            PrimaryOperationButton("Cancel", onCancel)
            Spacer(Modifier.width(8.dp))
            PrimaryOperationButton("Apply") { onApply(list) }
        }

        ConfirmDialog(
            visible = showErrorDialog,
            onDismissRequest = { showErrorDialog = false },
            onConfirm = { showErrorDialog = false },
            title = "Error",
            message = errorMessage ?: "No error message",
            isDangerous = true,
            showCancel = false
        )
    }
}