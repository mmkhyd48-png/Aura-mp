import 'dart:async';

import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'mta_link.dart';
import 'mta_world_connection.dart';

class MtaConnection extends StatefulWidget {
  const MtaConnection(
    this.server, {
    super.key,
    this.createLink = MtaLink.new,
    this.gameDirectory,
  });

  final Server server;
  final String? gameDirectory;
  final MtaLink Function(Server, int, String, String) createLink;

  @override
  State<MtaConnection> createState() => _MtaConnectionState();
}

class _MtaConnectionState extends State<MtaConnection>
    with WidgetsBindingObserver {
  final account = TextEditingController();
  final password = TextEditingController();
  late final port = TextEditingController(
    text: widget.server.host == '127.0.0.1' ? '22005' : '443',
  );
  Timer? timer;
  MtaLink? link;
  MtaSnapshot? snapshot;
  String? error;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    disconnect();
    password.dispose();
    account.dispose();
    port.dispose();
    super.dispose();
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.paused ||
        state == AppLifecycleState.detached) {
      password.clear();
      if (link != null) {
        setState(
          () => disconnect('Disconnected while the app was in the background.'),
        );
      }
    }
  }

  void disconnect([String? reason]) {
    timer?.cancel();
    unawaited(link?.close());
    link = null;
    snapshot = null;
    error = reason;
  }

  void connect() {
    if (link != null) return;
    try {
      final next = widget.createLink(
        widget.server,
        int.tryParse(port.text) ?? 0,
        account.text.trim(),
        password.text,
      );
      password.clear();
      setState(() {
        error = null;
        link = next;
      });
      unawaited(refresh(next));
    } on MtaLinkError catch (e) {
      setState(() => error = e.message);
    }
  }

  Future<void> refresh(MtaLink session) async {
    try {
      final data = await session.refresh();
      if (!mounted || session != link) return;
      setState(() => snapshot = data);
      timer = Timer(const Duration(seconds: 4), () => refresh(session));
    } on MtaLinkError catch (e) {
      if (mounted && session == link) setState(() => disconnect(e.message));
    }
  }

  @override
  Widget build(BuildContext context) {
    final data = snapshot;
    final theme = Theme.of(context);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Text('MTA server connection', style: theme.textTheme.headlineSmall),
        const SizedBox(height: 8),
        Text(widget.server.address),
        const SizedBox(height: 12),
        if (link == null) ...[
          const Text(
            'Connect to the aura_link resource for live server data. '
            'This does not join gameplay. Use only a dedicated account issued '
            'by a trusted server operator. Never enter an admin or game password.',
          ),
          const SizedBox(height: 16),
          TextField(
            controller: port,
            decoration: InputDecoration(
              labelText: widget.server.host == '127.0.0.1'
                  ? 'Loopback HTTP port'
                  : 'HTTPS port',
            ),
            keyboardType: TextInputType.number,
          ),
          const SizedBox(height: 12),
          TextField(
            controller: account,
            autocorrect: false,
            decoration: const InputDecoration(
              labelText: 'Resource account',
              hintText: 'aura_…',
            ),
          ),
          const SizedBox(height: 12),
          TextField(
            controller: password,
            obscureText: true,
            autocorrect: false,
            enableSuggestions: false,
            enableIMEPersonalizedLearning: false,
            decoration: const InputDecoration(labelText: 'Resource password'),
            onSubmitted: (_) => connect(),
          ),
          if (error != null)
            Padding(
              padding: const EdgeInsets.only(top: 12),
              child: Semantics(
                liveRegion: true,
                child: Text(
                  error!,
                  style: TextStyle(color: theme.colorScheme.error),
                ),
              ),
            ),
          const SizedBox(height: 16),
          FilledButton(
            onPressed: connect,
            child: const Text('Connect to resource'),
          ),
          const SizedBox(height: 8),
          OutlinedButton(
            onPressed: () => Navigator.of(context).push(
              MaterialPageRoute<void>(
                builder: (_) => MtaWorldConnection(
                  widget.server,
                  gameDirectory: widget.gameDirectory,
                ),
              ),
            ),
            child: const Text('Open optional Aura World sandbox'),
          ),
        ] else ...[
          if (data == null)
            const LinearProgressIndicator(
              semanticsLabel: 'Connecting to MTA resource',
            )
          else ...[
            Text(
              'Connected to ${data.name}',
              style: theme.textTheme.titleLarge,
            ),
            Text('MTA ${data.version}'),
            const SizedBox(height: 12),
            Text(
              '${data.players} / ${data.capacity} players  ·  ${data.links} resource connections',
            ),
            Text('Mode ${data.mode}  ·  Map ${data.map}'),
            Text('World time ${data.clock}  ·  Weather ${data.weather}'),
          ],
          const SizedBox(height: 16),
          OutlinedButton(
            onPressed: () => setState(() => disconnect()),
            child: Text(data == null ? 'Cancel' : 'Disconnect'),
          ),
        ],
      ],
    );
  }
}
