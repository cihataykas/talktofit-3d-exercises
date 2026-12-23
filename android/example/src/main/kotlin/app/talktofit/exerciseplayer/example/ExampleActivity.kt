package app.talktofit.exerciseplayer.example

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.material3.FilterChip
import androidx.compose.material3.FilterChipDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import app.talktofit.exerciseplayer.Exercise
import app.talktofit.exerciseplayer.ExerciseLibrary
import app.talktofit.exerciseplayer.ExercisePlayer
import app.talktofit.exerciseplayer.ExerciseSex
import app.talktofit.exerciseplayer.ExerciseTheme
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

class ExampleActivity : ComponentActivity() {
    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        enableEdgeToEdge()
        val library = ExerciseLibrary(assets)
        setContent {
            MaterialTheme(if (isSystemInDarkTheme()) darkColorScheme() else lightColorScheme()) {
                Surface(Modifier.fillMaxSize()) { Example(library) }
            }
        }
    }
}

@Composable
private fun Example(library: ExerciseLibrary) {
    val exercises by produceState(emptyList<Exercise>()) {
        value = withContext(Dispatchers.IO) { library.exercises() }
    }
    var open by remember { mutableStateOf<Exercise?>(null) }
    var search by remember { mutableStateOf("") }
    val list = rememberLazyListState()
    val exercise = open
    if (exercise != null) {
        BackHandler { open = null }
        Detail(exercise, library)
        return
    }
    val shown = remember(exercises, search) { exercises.filter { it.name.contains(search.trim(), ignoreCase = true) } }
    Column(Modifier.safeDrawingPadding()) {
        OutlinedTextField(
            search, { search = it }, Modifier.fillMaxWidth().padding(16.dp),
            placeholder = { Text("Search ${exercises.size} exercises") }, singleLine = true,
        )
        LazyColumn(state = list) {
            items(shown, key = { it.id }) {
                Text(it.name, Modifier.fillMaxWidth().clickable { open = it }.padding(horizontal = 24.dp, vertical = 14.dp))
            }
        }
    }
}

@Composable
private fun Detail(exercise: Exercise, library: ExerciseLibrary) {
    var sex by remember { mutableStateOf(ExerciseSex.MALE) }
    var playing by remember { mutableStateOf(true) }
    var slow by remember { mutableStateOf(false) }
    var muscle by remember { mutableIntStateOf(0) }
    var mistake by remember { mutableStateOf<Exercise.Mistake?>(null) }
    var wrong by remember { mutableStateOf(true) }
    var error by remember { mutableStateOf<String?>(null) }

    /** The mistake first, then the good form, then the whole body again. */
    fun pick(item: Exercise.Mistake) {
        if (item != mistake) {
            mistake = item
            wrong = true
        } else if (wrong) wrong = false else mistake = null
    }

    Column(Modifier.fillMaxSize()) {
        Column(Modifier.statusBarsPadding().padding(top = 12.dp)) {
            Text(exercise.name, Modifier.padding(horizontal = 16.dp), style = MaterialTheme.typography.titleLarge)
            Chips {
                exercise.muscles.forEachIndexed { i, item ->
                    FilterChip(muscle == i + 1, { muscle = if (muscle == i + 1) 0 else i + 1 }, { Text(item.name) })
                }
            }
        }
        ExercisePlayer(
            exercise, library, Modifier.weight(1f).fillMaxWidth(),
            sex = sex, playing = playing, speed = if (slow) 0.5f else 1f, mistake = mistake, wrong = wrong, muscle = muscle,
            theme = if (isSystemInDarkTheme()) ExerciseTheme.DARK else ExerciseTheme.SOFT_BLUE,
            onMuscle = { muscle = it }, onError = { error = it.message ?: "$it" },
        )
        error?.let { Text(it, Modifier.padding(16.dp), color = MaterialTheme.colorScheme.error) }
        Column(Modifier.background(MaterialTheme.colorScheme.surface).navigationBarsPadding().padding(vertical = 8.dp)) {
            Chips {
                for (item in exercise.mistakes) {
                    val active = item == mistake
                    val color = if (wrong) Color(0xffc62828) else Color(0xff2e7d32)
                    FilterChip(
                        active, { pick(item) },
                        { Text(if (!active) item.label else "${item.label}: ${if (wrong) "mistake" else "good form"}") },
                        colors = FilterChipDefaults.filterChipColors(selectedContainerColor = color, selectedLabelColor = Color.White),
                    )
                }
            }
            Row(Modifier.padding(horizontal = 16.dp), Arrangement.spacedBy(8.dp)) {
                TextButton({ playing = !playing }) { Text(if (playing) "Pause" else "Play") }
                FilterChip(slow, { slow = !slow }, { Text("0.5×") })
                for (body in ExerciseSex.entries) {
                    FilterChip(sex == body, { sex = body }, { Text(if (body == ExerciseSex.MALE) "Male" else "Female") })
                }
            }
        }
    }
}

@Composable
private fun Chips(content: @Composable () -> Unit) {
    Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 16.dp), Arrangement.spacedBy(8.dp)) { content() }
}
