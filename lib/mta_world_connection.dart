import 'dart:async';

import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'mta_link.dart';
import 'mta_world_link.dart';
import 'mta_companion_native_view.dart';

/// Explicit, opt-in resource sandbox. Never launch this as stock MTA gameplay.
class MtaWorldConnection extends StatefulWidget {
  const MtaWorldConnection(
    this.server, {
    super.key,
    this.createLink = MtaWorldLink.new,
    this.gameDirectory,
  });
  final Server server;
  final String? gameDirectory;
  final MtaWorldLink Function(Server, int, String, String) createLink;

  @override
  State<MtaWorldConnection> createState() => _MtaWorldConnectionState();
}

class _MtaWorldConnectionState extends State<MtaWorldConnection>
    with WidgetsBindingObserver {
  final account = TextEditingController();
  final password = TextEditingController();
  final chat = TextEditingController();
  late final port = TextEditingController(
    text: widget.server.host == '127.0.0.1' ? '22005' : '443',
  );
  MtaWorldLink? link;
  MtaWorldSnapshot? snapshot;
  final messages = <MtaWorldMessage>[];
  Timer? timer;
  String? error, queuedChat;
  double dx = 0, dy = 0, tapX = 0, tapY = 0;
  bool nativeVisible = false;
  MtaCompanionViewController? nativeController;
  String? nativeError;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    disconnect();
    for (final controller in [account, password, port, chat]) {
      controller.dispose();
    }
    super.dispose();
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.paused ||
        state == AppLifecycleState.detached ||
        state == AppLifecycleState.hidden) {
      password.clear();
      if (link != null) {
        setState(() => disconnect('Disconnected in background.'));
      }
    }
  }

  void disconnect([String? reason]) {
    timer?.cancel();
    unawaited(link?.close());
    link = null;
    snapshot = null;
    messages.clear();
    queuedChat = null;
    chat.clear();
    dx = dy = tapX = tapY = 0;
    nativeVisible = false;
    nativeController = null;
    nativeError = null;
    error = reason;
  }

  Future<void> connect() async {
    if (link != null) return;
    MtaWorldLink? candidate;
    try {
      final session = candidate = widget.createLink(
        widget.server,
        int.tryParse(port.text) ?? 0,
        account.text.trim(),
        password.text,
      );
      password.clear();
      setState(() {
        link = session;
        error = null;
      });
      final initial = await session.open();
      if (!mounted || link != session) return;
      setState(() => snapshot = initial);
      schedule(session);
    } on MtaLinkError catch (e) {
      if (mounted && link == candidate) setState(() => disconnect(e.message));
    }
  }

  void schedule(MtaWorldLink session) {
    timer = Timer(const Duration(milliseconds: 150), () => tick(session));
  }

  Future<void> tick(MtaWorldLink session) async {
    if (!mounted || link != session) return;
    var x = dx != 0 || dy != 0 ? dx : tapX;
    var y = dx != 0 || dy != 0 ? dy : tapY;
    if (nativeVisible) {
      x = y = 0;
      final renderer = nativeController;
      final current = snapshot;
      if (renderer != null && current != null) {
        try {
          final input = await renderer.exchange(current);
          if (!mounted || link != session) return;
          if (nativeVisible && nativeController == renderer && input != null) {
            x = input.x;
            y = input.y;
          }
        } catch (_) {
          if (!mounted || link != session) return;
          if (nativeController == renderer) {
            setState(() {
              nativeVisible = false;
              nativeController = null;
              nativeError = '3D view unavailable. Continuing with the map.';
            });
          }
        }
      }
    }
    tapX = tapY = 0;
    final text = queuedChat;
    queuedChat = null;
    try {
      final data = await session.step(x, y, chat: text);
      if (!mounted || link != session) return;
      setState(() {
        snapshot = data;
        messages.addAll(data.chat);
        if (messages.length > 32) messages.removeRange(0, messages.length - 32);
        if (text != null) error = null;
      });
    } on MtaWorldRateLimited {
      if (!mounted || link != session) return;
      if (text != null) {
        setState(() {
          if (chat.text.isEmpty) chat.text = text;
          error = 'Chat rate limit. Send again in a moment.';
        });
      }
    } on MtaLinkError catch (e) {
      if (mounted && link == session) setState(() => disconnect(e.message));
      return;
    }
    if (mounted && link == session) schedule(session);
  }

  void queueChat() {
    final value = chat.text.trim();
    if (queuedChat != null || !MtaWorldSnapshot.validChat(value)) {
      setState(
        () => error =
            'Enter a message of up to 160 UTF-8 bytes, without line breaks.',
      );
      return;
    }
    queuedChat = value;
    chat.clear();
  }

  Widget direction(String label, IconData icon, double x, double y) => Listener(
    onPointerDown: (_) {
      dx = x;
      dy = y;
    },
    onPointerUp: (_) {
      dx = dy = 0;
    },
    onPointerCancel: (_) {
      dx = dy = 0;
    },
    child: IconButton.filledTonal(
      tooltip: label,
      onPressed: () {
        tapX = x;
        tapY = y;
      },
      icon: Icon(icon),
    ),
  );

  @override
  Widget build(BuildContext context) {
    final data = snapshot;
    final theme = Theme.of(context);
    return Scaffold(
      appBar: AppBar(title: const Text('Aura World companion')),
      body: SafeArea(
        child: ListView(
          padding: const EdgeInsets.all(16),
          children: [
            Text(widget.server.address),
            const SizedBox(height: 8),
            const Text(
              'Operator-enabled MTA resource sandbox. Move a server-owned actor and chat with other Aura companions. This is not the native MTA player client or full GTA gameplay.',
            ),
            const SizedBox(height: 16),
            if (link == null) ...[
              TextField(
                controller: port,
                keyboardType: TextInputType.number,
                decoration: InputDecoration(
                  labelText: widget.server.host == '127.0.0.1'
                      ? 'Loopback HTTP port'
                      : 'HTTPS port',
                ),
              ),
              const SizedBox(height: 12),
              TextField(
                controller: account,
                autocorrect: false,
                decoration: const InputDecoration(
                  labelText: 'Dedicated resource account',
                  hintText: 'aura_…',
                ),
              ),
              const SizedBox(height: 12),
              TextField(
                controller: password,
                obscureText: true,
                enableSuggestions: false,
                autocorrect: false,
                enableIMEPersonalizedLearning: false,
                decoration: const InputDecoration(
                  labelText: 'Resource password',
                ),
                onSubmitted: (_) => connect(),
              ),
              const SizedBox(height: 12),
              FilledButton(
                onPressed: connect,
                child: const Text('Join companion sandbox'),
              ),
            ] else if (data == null) ...[
              const LinearProgressIndicator(),
            ] else ...[
              Text(
                'Companions: ${data.actors.length} · Native MTA players: ${data.nativePlayers}',
              ),
              Text(
                'You: actor ${data.localId} · ${data.local.x.toStringAsFixed(1)}, ${data.local.y.toStringAsFixed(1)}',
              ),
              const SizedBox(height: 12),
              if (widget.gameDirectory != null &&
                  MtaCompanionNativeView.supported)
                OutlinedButton(
                  onPressed: () => setState(() {
                    nativeVisible = !nativeVisible;
                    nativeController = null;
                    nativeError = null;
                    dx = dy = tapX = tapY = 0;
                  }),
                  child: Text(
                    nativeVisible
                        ? 'Return to map'
                        : 'Open experimental 3D companion',
                  ),
                ),
              if (nativeError != null)
                Text(
                  nativeError!,
                  style: TextStyle(color: theme.colorScheme.error),
                ),
              if (nativeVisible)
                AspectRatio(
                  aspectRatio: 1.5,
                  child: MtaCompanionNativeView(
                    gameDirectory: widget.gameDirectory!,
                    onCreated: (controller) {
                      if (mounted && nativeVisible && link != null) {
                        nativeController = controller;
                      }
                    },
                  ),
                )
              else ...[
                Semantics(
                  label: 'Sandbox map showing ${data.actors.length} actors',
                  child: AspectRatio(
                    aspectRatio: 1.5,
                    child: CustomPaint(
                      painter: _WorldMap(data, theme.colorScheme),
                    ),
                  ),
                ),
                Center(
                  child: direction('Move north', Icons.keyboard_arrow_up, 0, 1),
                ),
                Row(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    direction('Move west', Icons.keyboard_arrow_left, -1, 0),
                    direction('Move south', Icons.keyboard_arrow_down, 0, -1),
                    direction('Move east', Icons.keyboard_arrow_right, 1, 0),
                  ],
                ),
              ],
              const SizedBox(height: 12),
              Text('Companion chat', style: theme.textTheme.titleMedium),
              for (final message
                  in messages.reversed.take(10).toList().reversed)
                Text('Actor ${message.actor}: ${message.text}'),
              TextField(
                controller: chat,
                maxLength: 160,
                maxLines: 1,
                decoration: const InputDecoration(labelText: 'Message'),
                onSubmitted: (_) => queueChat(),
              ),
              FilledButton.tonal(
                onPressed: queueChat,
                child: const Text('Send message'),
              ),
            ],
            if (error != null)
              Padding(
                padding: const EdgeInsets.symmetric(vertical: 12),
                child: Semantics(
                  liveRegion: true,
                  child: Text(
                    error!,
                    style: TextStyle(color: theme.colorScheme.error),
                  ),
                ),
              ),
            if (link != null)
              OutlinedButton(
                onPressed: () => setState(() => disconnect()),
                child: Text(data == null ? 'Cancel' : 'Leave sandbox'),
              ),
          ],
        ),
      ),
    );
  }
}

class _WorldMap extends CustomPainter {
  const _WorldMap(this.data, this.colors);
  final MtaWorldSnapshot data;
  final ColorScheme colors;

  @override
  void paint(Canvas canvas, Size size) {
    final background = Paint()..color = colors.surfaceContainerHighest;
    canvas.drawRect(Offset.zero & size, background);
    final grid = Paint()
      ..color = colors.outlineVariant
      ..strokeWidth = 1;
    for (var i = 1; i < 8; i++) {
      canvas.drawLine(
        Offset(size.width * i / 8, 0),
        Offset(size.width * i / 8, size.height),
        grid,
      );
      canvas.drawLine(
        Offset(0, size.height * i / 8),
        Offset(size.width, size.height * i / 8),
        grid,
      );
    }
    for (final actor in data.actors) {
      final point = Offset(
        ((actor.x - 1576) / 48).clamp(0.0, 1.0).toDouble() * size.width,
        ((-2476 - actor.y) / 48).clamp(0.0, 1.0).toDouble() * size.height,
      );
      final paint = Paint()
        ..color = actor.id == data.localId ? colors.primary : colors.tertiary;
      canvas.drawCircle(point, actor.id == data.localId ? 7 : 5, paint);
    }
  }

  @override
  bool shouldRepaint(_WorldMap oldDelegate) =>
      oldDelegate.data != data || oldDelegate.colors != colors;
}
