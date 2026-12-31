package io.github.ald3b4r4n.etheria.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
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
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.Logout
import androidx.compose.material.icons.automirrored.rounded.Send
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.ContentCopy
import androidx.compose.material.icons.rounded.Groups
import androidx.compose.material.icons.rounded.HourglassEmpty
import androidx.compose.material.icons.rounded.Lock
import androidx.compose.material.icons.rounded.Login
import androidx.compose.material.icons.rounded.Memory
import androidx.compose.material.icons.rounded.PersonAdd
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Terrain
import androidx.compose.material.icons.rounded.Star
import androidx.compose.material.icons.rounded.WifiFind
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import io.github.ald3b4r4n.etheria.core.Battle
import io.github.ald3b4r4n.etheria.core.Catalog
import io.github.ald3b4r4n.etheria.core.GameMap
import io.github.ald3b4r4n.etheria.core.Level
import io.github.ald3b4r4n.etheria.core.RandomMap
import io.github.ald3b4r4n.etheria.core.Seat
import io.github.ald3b4r4n.etheria.core.gameName
import io.github.ald3b4r4n.etheria.core.net.Block
import io.github.ald3b4r4n.etheria.core.net.Found
import io.github.ald3b4r4n.etheria.core.net.Lobby
import io.github.ald3b4r4n.etheria.core.net.Place
import io.github.ald3b4r4n.etheria.core.net.Room
import io.github.ald3b4r4n.etheria.core.net.RoomGuest
import io.github.ald3b4r4n.etheria.core.net.RoomHost
import io.github.ald3b4r4n.etheria.core.net.Talk
import io.github.ald3b4r4n.etheria.core.net.Tie
import io.github.ald3b4r4n.etheria.core.tr
import io.github.ald3b4r4n.etheria.ui.AppState
import io.github.ald3b4r4n.etheria.ui.DataState
import io.github.ald3b4r4n.etheria.ui.Screen
import io.github.ald3b4r4n.etheria.ui.components.CardHeader
import io.github.ald3b4r4n.etheria.ui.components.ConfirmDialog
import io.github.ald3b4r4n.etheria.ui.components.EtheriaCard
import io.github.ald3b4r4n.etheria.ui.components.FullDialog
import io.github.ald3b4r4n.etheria.ui.components.GoldButton
import io.github.ald3b4r4n.etheria.ui.components.GoldProgressBar
import io.github.ald3b4r4n.etheria.ui.components.GoldProgressBar
import io.github.ald3b4r4n.etheria.ui.components.Muted
import io.github.ald3b4r4n.etheria.ui.components.OutlineButton
import io.github.ald3b4r4n.etheria.ui.components.Page
import io.github.ald3b4r4n.etheria.ui.components.Picker
import io.github.ald3b4r4n.etheria.ui.components.SectionTitle
import io.github.ald3b4r4n.etheria.ui.components.SwitchRow
import io.github.ald3b4r4n.etheria.ui.theme.Brand

/** O jogo em rede: abrir uma sala, achar a dos outros e arrumar a partida juntos. */
@Composable
fun NetworkScreen(state: AppState, wide: Boolean) {
    val data by state.platform.dataState.collectAsState()
    val ready = data as? DataState.Ready
    if (ready == null) {
        Page {
            SectionTitle(tr("Jogar em rede", "Jugar en red", "Play online"))
            DataCard(state, data)
        }
        return
    }
    val lobby by state.online.lobby.collectAsState()
    val l = lobby ?: return Door(state, wide)
    val room by l.room.collectAsState()
    val tie by l.tie.collectAsState()
    val r = room
    if (r != null) Table(state, ready.catalog, l, r, tie, wide)
    else Page {
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
                CardHeader(Icons.Rounded.Login, tr("Entrando na sala", "Entrando en la sala", "Joining the room"), null)
                GoldProgressBar(0f, indeterminate = true)
                OutlineButton(tr("Cancelar", "Cancelar", "Cancel"), { state.online.leave() })
            }
        }
    }
}

// ---- antes de entrar

@Composable
private fun Door(state: AppState, wide: Boolean) {
    val online = state.online
    val found by online.found.collectAsState()
    val hero by state.hero.collectAsState()
    var name by rememberSaveable { mutableStateOf(online.name) }
    var asking by remember { mutableStateOf<Found?>(null) }
    DisposableEffect(Unit) {
        online.search(true)
        onDispose { online.search(false) }
    }
    val open: @Composable () -> Unit = {
        var password by rememberSaveable { mutableStateOf("") }
        SectionTitle(tr("Abrir uma sala", "Abrir una sala", "Open a room"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Muted(tr("Você escolhe o mapa e as regras. Os outros entram pela rede local ou pelo endereço deste aparelho.", "Tú eliges el mapa y las reglas. Los demás entran por la red local o con la dirección de este dispositivo.", "You choose the map and the rules. The others join over the local network or with this device's address."))
                Field(password, { password = it.take(40) }, tr("Senha (se quiser)", "Contraseña (opcional)", "Password (optional)"))
                GoldButton(tr("Abrir sala", "Abrir sala", "Open room"), { online.create("", password) }, Modifier.fillMaxWidth(), icon = Icons.Rounded.Add)
            }
        }
    }
    val enter: @Composable () -> Unit = {
        var address by rememberSaveable { mutableStateOf(online.lastAddress) }
        var password by rememberSaveable { mutableStateOf("") }
        val target = online.parse(address)
        SectionTitle(tr("Entrar numa sala", "Entrar en una sala", "Join a room"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                if (found.isEmpty()) CardHeader(Icons.Rounded.WifiFind, tr("Procurando na rede local…", "Buscando en la red local…", "Searching the local network…"), tr("As salas abertas aparecem aqui sozinhas", "Las salas abiertas aparecen aquí solas", "Open rooms show up here by themselves"))
                found.forEach { f -> FoundRow(f, state.platform.appVersion) { if (f.locked) asking = f else online.join(f.address, f.port, "") } }
                Muted(tr("Ou digite o endereço de quem abriu a sala:", "O escribe la dirección de quien abrió la sala:", "Or type the address of whoever opened the room:"))
                Field(address, { address = it.take(120) }, tr("Endereço (192.168.0.10)", "Dirección (192.168.0.10)", "Address (192.168.0.10)"))
                Field(password, { password = it.take(40) }, tr("Senha (se houver)", "Contraseña (si la hay)", "Password (if any)"))
                OutlineButton(tr("Entrar", "Entrar", "Join"), {
                    target?.let { (host, port) ->
                        online.remember(address)
                        online.join(host, port, password)
                    }
                }, Modifier.fillMaxWidth(), enabled = target != null, icon = Icons.Rounded.Login)
            }
        }
    }
    Page(1000.dp) {
        SectionTitle(tr("Jogar em rede", "Jugar en red", "Play online"))
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                CardHeader(
                    Icons.Rounded.Groups, tr("Até oito jogadores, no celular e no PC", "Hasta ocho jugadores, en el móvil y en el PC", "Up to eight players, on phone and PC"),
                    tr("Todos precisam da mesma versão do Etheria, da própria cópia do jogo e dos mesmos mods ligados.", "Todos necesitan la misma versión de Etheria, su propia copia del juego y los mismos mods activados.", "Everyone needs the same version of Etheria, their own copy of the game and the same mods turned on."),
                )
                Field(name, { name = heroName(it); online.name = name }, tr("Seu nome na sala", "Tu nombre en la sala", "Your name in the room"))
                if (hero.exists) Muted(tr("Você luta com ${hero.name}, do nível ${hero.level}.", "Luchas con ${hero.name}, de nivel ${hero.level}.", "You fight with ${hero.name}, level ${hero.level}."))
            }
        }
        if (wide) Row(horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(14.dp)) { enter() }
            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(14.dp)) { open() }
        } else {
            enter()
            open()
        }
        EtheriaCard(Modifier.fillMaxWidth()) {
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Text(tr("Pela internet", "Por internet", "Over the internet"), style = MaterialTheme.typography.titleSmall)
                Muted(
                    tr(
                        "Quem abre a sala libera a porta TCP ${Lobby.PORT} no roteador e passa o endereço público, ou todos entram na mesma VPN e usam o endereço dela. No Windows, aceite o pedido do firewall na primeira sala.",
                        "Quien abre la sala libera el puerto TCP ${Lobby.PORT} en el router y pasa la dirección pública, o todos entran en la misma VPN y usan la dirección de ella. En Windows, acepta la petición del cortafuegos en la primera sala.",
                        "Whoever opens the room forwards TCP port ${Lobby.PORT} on the router and shares the public address, or everyone joins the same VPN and uses its address. On Windows, accept the firewall prompt the first time.",
                    ),
                )
            }
        }
        Spacer(Modifier.height(4.dp))
    }
    asking?.let { f ->
        FullDialog({ asking = null }, 420.dp) {
            var password by remember { mutableStateOf("") }
            Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                CardHeader(Icons.Rounded.Lock, f.title, tr("Esta sala pede uma senha", "Esta sala pide una contraseña", "This room asks for a password"))
                Field(password, { password = it.take(40) }, tr("Senha", "Contraseña", "Password"))
                GoldButton(tr("Entrar", "Entrar", "Join"), {
                    asking = null
                    online.join(f.address, f.port, password)
                }, Modifier.fillMaxWidth(), icon = Icons.Rounded.Login)
            }
        }
    }
}

@Composable
private fun FoundRow(f: Found, version: String, onJoin: () -> Unit) {
    val why = when {
        f.version != version -> tr("Etheria ${f.version}: a versão precisa ser a mesma", "Etheria ${f.version}: la versión debe ser la misma", "Etheria ${f.version}: the version must match")
        f.playing -> tr("Em partida", "En partida", "In a match")
        f.people >= f.capacity -> tr("Cheia", "Llena", "Full")
        else -> null
    }
    Row(
        Modifier.fillMaxWidth().clip(CutCornerShape(6.dp)).background(MaterialTheme.colorScheme.surfaceContainerHighest).border(1.dp, if (why == null) Brand.Gold else MaterialTheme.colorScheme.outlineVariant, CutCornerShape(6.dp))
            .clickable(enabled = why == null, onClick = onJoin).padding(12.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(f.title, style = MaterialTheme.typography.titleSmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
            Muted("${if (f.map.isEmpty()) RandomMap.title() else gameName(f.map.removePrefix("C_"))} · ${f.people}/${f.capacity}" + why?.let { " · $it" }.orEmpty())
        }
        if (f.locked) Icon(Icons.Rounded.Lock, tr("Com senha", "Con contraseña", "Password"), Modifier.size(20.dp), tint = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

@Composable
private fun Field(value: String, onChange: (String) -> Unit, label: String, modifier: Modifier = Modifier.fillMaxWidth()) =
    OutlinedTextField(value, onChange, modifier, singleLine = true, shape = CutCornerShape(6.dp), label = { Text(label) })

// ---- a sala

@Composable
private fun Table(state: AppState, catalog: Catalog, lobby: Lobby, room: Room, tie: Tie, wide: Boolean) {
    val host = lobby as? RoomHost
    val rules by state.campaign.rules.collectAsState()
    val names = rules?.data?.battleNames.orEmpty()
    var picking by remember { mutableStateOf(false) }
    val map = room.map(catalog)
    val own by state.maps.collectAsState()
    fun change(f: (Battle) -> Battle) {
        if (host?.setBattle(f) == false) state.toast(tr("Há mais jogadores na sala do que lugares nesse mapa.", "Hay más jugadores en la sala que lugares en ese mapa.", "The room has more players than that map has places."))
    }
    val table: @Composable () -> Unit = {
        Header(state, lobby, room, tie)
        if (host != null && !room.playing) {
            MapSummary(catalog, names, map) { picking = true }
        } else GuestMap(catalog, names, room, map)
        Places(catalog, lobby, room)
        if (host != null && !room.playing && room.battle.isRandom) RandomMapCard(room.battle, change = ::change)
        if (host != null && !room.playing) {
            EtheriaCard(Modifier.fillMaxWidth()) {
                SwitchRow(
                    tr("Compensar os heróis mais fracos", "Compensar a los héroes más débiles", "Make up for weaker heroes"),
                    tr("Quem enfrenta um herói de nível maior começa com mais tropas", "Quien se enfrenta a un héroe de nivel mayor empieza con más tropas", "Whoever faces a higher-level hero starts with more troops"), room.handicap,
                ) { host.setHandicap(it) }
            }
            val hero by state.hero.collectAsState()
            BattleOptions(room.battle, hero, online = true, change = ::change)
        } else {
            SectionTitle(tr("Regras", "Reglas", "Rules"))
            EtheriaCard(Modifier.fillMaxWidth()) {
                Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    (rulesText(room.battle) + if (room.handicap) listOf(tr("Quem enfrenta um herói mais forte começa com mais tropas", "Quien se enfrenta a un héroe más fuerte empieza con más tropas", "Whoever faces a stronger hero starts with more troops")) else emptyList()).forEach { Text(it, style = MaterialTheme.typography.bodyMedium) }
                }
            }
        }
    }
    if (wide) Row(Modifier.fillMaxSize().padding(start = 16.dp, top = 12.dp, end = 16.dp), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
        Column(Modifier.weight(0.64f).fillMaxHeight().verticalScroll(rememberScrollState()).padding(bottom = 12.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) { table() }
        Column(Modifier.weight(0.36f).fillMaxHeight()) {
            Conversation(lobby, room, Modifier.weight(1f))
            GoButton(lobby, room)
        }
    } else Column(Modifier.fillMaxSize().padding(horizontal = 14.dp)) {
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(top = 14.dp, bottom = 10.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            table()
            SectionTitle(tr("Conversa", "Conversación", "Chat"))
            Conversation(lobby, room, Modifier.height(280.dp))
        }
        GoButton(lobby, room)
    }
    if (picking) FullDialog({ picking = false }) {
        MapPicker(catalog, own.filter { it.players > 1 }, names, room.battle.map, Modifier.fillMaxSize().padding(14.dp)) { m ->
            change { it.copy(map = m?.file ?: RandomMap.MAP) }
            picking = false
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Header(state: AppState, lobby: Lobby, room: Room, tie: Tie) {
    var leaving by remember { mutableStateOf(false) }
    val away by lobby.away.collectAsState()
    val addresses by state.online.addresses.collectAsState()
    EtheriaCard(Modifier.fillMaxWidth(), highlight = away || tie == Tie.Retrying) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            CardHeader(
                Icons.Rounded.Groups, room.title,
                when {
                    tie == Tie.Retrying -> tr("A ligação caiu. Tentando de novo…", "La conexión se cayó. Reintentando…", "The connection dropped. Trying again…")
                    away -> tr("A partida continua sem você, com a máquina no seu lugar", "La partida sigue sin ti, con la máquina en tu lugar", "The match goes on without you, with the computer in your seat")
                    room.playing -> tr("Partida em andamento; a sala volta quando todos terminarem", "Partida en curso; la sala vuelve cuando todos terminen", "Match in progress; the room comes back when everyone is done")
                    else -> tr("${room.people.size} de ${room.capacity} jogadores", "${room.people.size} de ${room.capacity} jugadores", "${room.people.size} of ${room.capacity} players")
                },
            ) { IconButton({ leaving = true }) { Icon(Icons.AutoMirrored.Rounded.Logout, tr("Sair da sala", "Salir de la sala", "Leave the room")) } }
            if (away) FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                GoldButton(tr("Voltar à partida", "Volver a la partida", "Return to the match"), { lobby.back() }, icon = Icons.Rounded.PlayArrow)
                OutlineButton(tr("Desistir dela", "Abandonarla", "Give it up"), { lobby.giveUp() }, Modifier.height(56.dp))
            }
            if (lobby is RoomHost && !room.playing && addresses.isNotEmpty()) {
                val suffix = if (lobby.port == Lobby.PORT) "" else ":${lobby.port}"
                Muted(tr("Endereço para quem vai entrar:", "Dirección para quien va a entrar:", "Address for those joining:"))
                FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    addresses.take(4).forEach { a ->
                        Row(
                            Modifier.clip(CutCornerShape(5.dp)).background(MaterialTheme.colorScheme.surfaceContainerHighest).clickable {
                                state.platform.copyText(a + suffix)
                                state.toast(tr("Endereço copiado", "Dirección copiada", "Address copied"))
                            }.padding(horizontal = 10.dp, vertical = 7.dp),
                            verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp),
                        ) {
                            Text(a + suffix, style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
                            Icon(Icons.Rounded.ContentCopy, tr("Copiar", "Copiar", "Copy"), Modifier.size(16.dp), tint = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                    }
                }
            }
        }
    }
    if (leaving) ConfirmDialog(
        if (lobby.hosting) tr("Fechar a sala?", "¿Cerrar la sala?", "Close the room?") else tr("Sair da sala?", "¿Salir de la sala?", "Leave the room?"),
        if (lobby.hosting) tr("Ela acaba para todos. Uma partida em andamento segue em cada aparelho só contra a máquina.", "Se acaba para todos. Una partida en curso sigue en cada dispositivo solo contra la máquina.", "It ends for everyone. A match in progress goes on in each device against the computer only.")
        else if (room.playing) tr("Você desiste da partida e a máquina fica no seu lugar.", "Abandonas la partida y la máquina ocupa tu lugar.", "You give up the match and the computer takes your seat.")
        else tr("Seu lugar fica livre para outro jogador.", "Tu lugar queda libre para otro jugador.", "Your seat becomes free for another player."),
        if (lobby.hosting) tr("Fechar", "Cerrar", "Close") else tr("Sair", "Salir", "Leave"), { leaving = false },
    ) { state.online.leave() }
}

@Composable
private fun GuestMap(catalog: Catalog, names: Map<String, String>, room: Room, map: GameMap?) {
    if (room.battle.isRandom || map != null) return MapSummary(catalog, names, map, null)
    EtheriaCard(Modifier.fillMaxWidth(), highlight = true) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            if (room.homemade) {
                CardHeader(Icons.Rounded.Terrain, room.mapName, tr("Recebendo este mapa do anfitrião", "Recibiendo este mapa del anfitrión", "Getting this map from the host"))
                GoldProgressBar(0f, indeterminate = true)
            } else CardHeader(
                Icons.Rounded.Close, gameName(room.mapName),
                tr("Este mapa não existe na sua cópia do jogo, ou é outra versão dele. O anfitrião precisa escolher outro.", "Este mapa no existe en tu copia del juego, o es otra versión. El anfitrión tiene que elegir otro.", "This map is missing from your copy of the game, or it is a different version. The host has to pick another."), Brand.Red,
            )
        }
    }
}

// ---- os lugares

@Composable
private fun Places(catalog: Catalog, lobby: Lobby, room: Room) {
    val host = lobby as? RoomHost
    var racing by remember { mutableIntStateOf(-1) }
    var kicking by remember { mutableIntStateOf(-1) }
    fun seat(i: Int, f: (Seat) -> Seat) = if (i == room.me) lobby.change(f) else host?.setSeat(i, f) ?: Unit
    EtheriaCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(vertical = 8.dp)) {
            for (i in 0 until room.capacity) {
                val place = room.places[i]
                if (place == Place.CLOSED && (host == null || room.playing)) continue
                when (place) {
                    Place.PERSON, Place.AI -> PlaceRow(catalog, room, i, mine = !room.playing && (i == room.me || host != null && place == Place.AI), canClose = host != null && !room.playing && i != room.me,
                        onRace = { racing = i }, onClose = { if (place == Place.PERSON) kicking = i else host?.setPlace(i, Place.FREE) }) { f -> seat(i, f) }
                    else -> EmptyRow(lobby, room, i)
                }
            }
        }
    }
    if (racing >= 0) FullDialog({ racing = -1 }) {
        RacePicker(catalog, room.battle.seats[racing].race) { id ->
            seat(racing) { it.copy(race = id) }
            racing = -1
        }
    }
    if (kicking >= 0) room.people[kicking]?.let { p ->
        ConfirmDialog(tr("Tirar ${p.name} da sala?", "¿Sacar a ${p.name} de la sala?", "Remove ${p.name} from the room?"), tr("Não vai poder voltar a esta sala.", "No podrá volver a esta sala.", "They will not be able to come back to this room."), tr("Tirar", "Sacar", "Remove"), { kicking = -1 }) { host?.kick(kicking) }
    } ?: run { kicking = -1 }
}

@Composable
private fun EmptyRow(lobby: Lobby, room: Room, i: Int) {
    val free = room.places[i] == Place.FREE
    Row(Modifier.fillMaxWidth().heightIn(min = 56.dp).padding(horizontal = 12.dp, vertical = 4.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
        Spacer(Modifier.width(22.dp))
        Icon(if (free) Icons.Rounded.HourglassEmpty else Icons.Rounded.Close, null, tint = MaterialTheme.colorScheme.onSurfaceVariant)
        Muted(if (free) tr("Esperando um jogador", "Esperando un jugador", "Waiting for a player") else tr("Lugar fechado", "Lugar cerrado", "Closed seat"), Modifier.weight(1f))
        if (free && !room.playing) OutlineButton(tr("Sentar aqui", "Sentarse aquí", "Sit here"), { lobby.move(i) })
        val host = lobby as? RoomHost
        if (host != null && !room.playing) Picker(
            tr("Mudar", "Cambiar", "Change"),
            listOf(Place.FREE to tr("Esperar um jogador", "Esperar un jugador", "Wait for a player"), Place.AI to tr("Computador", "Ordenador", "Computer"), Place.CLOSED to tr("Fechar", "Cerrar", "Close")).filter { it.first != room.places[i] },
        ) { host.setPlace(i, it) }
    }
}

@Composable
private fun PlaceRow(catalog: Catalog, room: Room, i: Int, mine: Boolean, canClose: Boolean, onRace: () -> Unit, onClose: () -> Unit, change: ((Seat) -> Seat) -> Unit) {
    val s = room.battle.seats[i]
    val person = room.people[i]
    val race = catalog.race(s.race)
    val funds = startingResources()
    fun fundsText(v: Int) = funds.firstOrNull { it.first == v }?.second?.lowercase()?.let { tr("Recursos: $it", "Recursos: $it", "Resources: $it") } ?: tr("Recursos", "Recursos", "Resources")
    val pickers: @Composable () -> Unit = {
        if (mine) {
            if (person == null) Picker(s.level.label, Level.entries.map { it to it.label }) { l -> change { it.copy(level = l) } }
            Picker(tr("Time ${s.team + 1}", "Eq. ${s.team + 1}", "Team ${s.team + 1}"), (0 until 8).map { it to tr("Time ${it + 1}", "Equipo ${it + 1}", "Team ${it + 1}") }) { t -> change { it.copy(team = t) } }
            Picker(fundsText(s.resources), listOf(-1 to tr("Os mesmos da batalha", "Los mismos de la batalla", "Same as the battle")) + funds) { v -> change { it.copy(resources = v) } }
        } else Muted(listOfNotNull(if (person == null) s.level.label else null, tr("Time ${s.team + 1}", "Equipo ${s.team + 1}", "Team ${s.team + 1}"), if (s.resources >= 0) fundsText(s.resources) else null).joinToString(" · "))
    }
    BoxWithConstraints(Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 5.dp)) {
        val narrow = maxWidth < 620.dp
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Box(
                    Modifier.size(width = 22.dp, height = 48.dp).clip(CutCornerShape(5.dp)).background(TeamColors[s.color % TeamColors.size]).border(1.dp, Color.Black.copy(alpha = 0.5f), CutCornerShape(5.dp))
                        .clickable(enabled = mine && room.freeColors.isNotEmpty()) { change { x -> x.copy(color = room.freeColors.firstOrNull { it > x.color } ?: room.freeColors.first()) } },
                )
                Row(Modifier.weight(1f).clip(CutCornerShape(5.dp)).clickable(enabled = mine, onClick = onRace), verticalAlignment = Alignment.CenterVertically) {
                    RaceFace(catalog, race, 48)
                    Spacer(Modifier.width(10.dp))
                    Column {
                        val title = race?.title ?: tr("Raça sorteada", "Raza al azar", "Random race")
                        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            if (person == null) Icon(Icons.Rounded.Memory, null, Modifier.size(18.dp), tint = MaterialTheme.colorScheme.onSurfaceVariant)
                            Text(person?.name ?: tr("Computador", "Ordenador", "Computer"), Modifier.weight(1f, fill = false), style = MaterialTheme.typography.titleSmall, color = if (i == room.me) MaterialTheme.colorScheme.primary else Color.Unspecified, maxLines = 1, overflow = TextOverflow.Ellipsis)
                            if (person?.host == true) Icon(Icons.Rounded.Star, tr("Anfitrião", "Anfitrión", "Host"), Modifier.size(18.dp), tint = Brand.Gold)
                            if (person?.ready == true) Icon(Icons.Rounded.CheckCircle, tr("Pronto", "Listo", "Ready"), Modifier.size(18.dp), tint = Brand.Green)
                        }
                        Muted(listOfNotNull(
                            title,
                            person?.let { p -> if (p.cls.isEmpty()) tr("herói nível ${p.level}", "héroe nivel ${p.level}", "level ${p.level} hero") else tr("${catalog.className(p.cls)} nível ${p.level}", "${catalog.className(p.cls)} nivel ${p.level}", "level ${p.level} ${catalog.className(p.cls)}") },
                            person?.let { p -> if (!p.linked) tr("caiu", "desconectado", "disconnected") else if (!p.hasMap) if (room.homemade) tr("recebendo o mapa", "recibiendo el mapa", "getting the map") else tr("sem este mapa", "sin este mapa", "missing this map") else if (p.ping > 0) "${p.ping} ms" else null },
                        ).joinToString(" · "))
                    }
                }
                if (!narrow) pickers()
                if (canClose) IconButton(onClose, Modifier.size(32.dp)) { Icon(Icons.Rounded.Close, tr("Tirar", "Quitar", "Remove")) }
            }
            if (narrow) Row(Modifier.padding(start = 30.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) { pickers() }
        }
    }
}

/** Começar, para o anfitrião; estar pronto, para os outros. */
@Composable
private fun GoButton(lobby: Lobby, room: Room) {
    val whole = Modifier.fillMaxWidth().padding(vertical = 10.dp)
    if (room.playing) return
    if (lobby is RoomHost) {
        val why = when (room.block) {
            null -> null
            Block.ALONE -> tr("Falta um adversário: espere alguém ou ponha o computador", "Falta un rival: espera a alguien o pon al ordenador", "An opponent is missing: wait for someone or add the computer")
            Block.ONE_TEAM -> tr("Todos estão no mesmo time", "Todos están en el mismo equipo", "Everyone is on the same team")
            Block.NO_MAP -> if (room.homemade) tr("Mandando o mapa a quem não tem", "Enviando el mapa a quien no lo tiene", "Sending the map to whoever is missing it") else tr("Alguém não tem este mapa", "Alguien no tiene este mapa", "Someone is missing this map")
            Block.NOT_READY -> tr("Esperando todos ficarem prontos", "Esperando que todos estén listos", "Waiting for everyone to be ready")
        }
        Column(whole, horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(6.dp)) {
            if (why != null) Muted(why)
            GoldButton(tr("Começar a partida", "Comenzar la partida", "Start the match"), { lobby.start() }, Modifier.fillMaxWidth(), enabled = why == null, icon = Icons.Rounded.PlayArrow)
        }
    } else if (lobby is RoomGuest) {
        val me = room.people[room.me] ?: return
        if (me.ready) OutlineButton(tr("Pronto! Toque para desmarcar", "¡Listo! Toca para desmarcar", "Ready! Tap to undo"), { lobby.setReady(false) }, whole.heightIn(min = 56.dp), icon = Icons.Rounded.CheckCircle)
        else GoldButton(tr("Estou pronto", "Estoy listo", "I'm ready"), { lobby.setReady(true) }, whole, enabled = me.hasMap, icon = Icons.Rounded.CheckCircle, subtitle = tr("O anfitrião começa quando todos estiverem", "El anfitrión empieza cuando todos lo estén", "The host starts once everyone is"))
    }
}

@Composable
private fun Conversation(lobby: Lobby, room: Room, modifier: Modifier) {
    val talk by lobby.talk.collectAsState()
    var text by rememberSaveable { mutableStateOf("") }
    val list = rememberLazyListState()
    LaunchedEffect(talk) { if (talk.isNotEmpty()) list.animateScrollToItem(talk.size - 1) }
    fun send() {
        if (text.isNotBlank()) lobby.say(text)
        text = ""
    }
    EtheriaCard(modifier.fillMaxWidth()) {
        LazyColumn(Modifier.weight(1f).fillMaxWidth().padding(horizontal = 14.dp), list, verticalArrangement = Arrangement.spacedBy(5.dp, Alignment.Bottom)) {
            items(talk) { t -> TalkLine(t, room) }
        }
        Row(Modifier.padding(10.dp), verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(
                text, { text = it.take(200) }, Modifier.weight(1f), singleLine = true, shape = CutCornerShape(6.dp), placeholder = { Text(tr("Escreva aos outros", "Escribe a los demás", "Write to the others")) },
                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Send), keyboardActions = KeyboardActions(onSend = { send() }),
            )
            IconButton(::send) { Icon(Icons.AutoMirrored.Rounded.Send, tr("Enviar", "Enviar", "Send"), tint = MaterialTheme.colorScheme.primary) }
        }
    }
}

@Composable
private fun TalkLine(t: Talk, room: Room) {
    when (t.kind) {
        Talk.Kind.SAID -> {
            // A cor do lugar, puxada para a do texto: azul puro some no fundo escuro.
            val color = if (t.seat in 0 until 8) lerp(TeamColors[room.battle.seats[t.seat].color % TeamColors.size], MaterialTheme.colorScheme.onSurface, 0.35f) else MaterialTheme.colorScheme.primary
            Text(buildAnnotatedString {
                withStyle(SpanStyle(color = color, fontWeight = FontWeight.Bold)) { append(t.name + ": ") }
                append(t.text)
            }, style = MaterialTheme.typography.bodyMedium)
        }
        Talk.Kind.JOINED -> Muted(tr("${t.name} entrou na sala", "${t.name} entró en la sala", "${t.name} joined the room"))
        Talk.Kind.LEFT -> Muted(tr("${t.name} saiu da sala", "${t.name} salió de la sala", "${t.name} left the room"))
        Talk.Kind.KICKED -> Muted(tr("O anfitrião tirou ${t.name} da sala", "El anfitrión sacó a ${t.name} de la sala", "The host removed ${t.name} from the room"))
    }
}
