import 'dart:async';
import 'dart:io';

import 'package:dio/dio.dart';
import 'package:file_picker/file_picker.dart';
import 'package:flutter/foundation.dart'
    show TargetPlatform, defaultTargetPlatform;
import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:url_launcher/url_launcher.dart';

import 'config.dart';
import 'files.dart';
import 'launch.dart';
import 'mta_connection.dart';
import 'query.dart';

const canvas = Color(0xff09070e);
const panel = Color(0xff120e1c);
const line = Color(0xff2a1e42);
const muted = Color(0xffaca0be);
const green = Color(0xff22c55e);
const amber = Color(0xfff59e0b);
const accents = {
  'Neon Violet': Color(0xff9333ea),
  'Electric Blue': Color(0xff3579f6),
  'Emerald': Color(0xff10b981),
  'Amber': Color(0xfff59e0b),
  'Crimson': Color(0xfff43f5e),
  'Cyan': Color(0xff06b6d4),
};

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final config = ConfigService(await SharedPreferences.getInstance())..load();
  runApp(AuraApp(config: config));
}

class AuraApp extends StatefulWidget {
  const AuraApp({super.key, required this.config});
  final ConfigService config;
  @override
  State<AuraApp> createState() => _AuraAppState();
}

class _AuraAppState extends State<AuraApp> {
  @override
  Widget build(BuildContext context) {
    final color =
        accents[widget.config.string('accent')] ?? accents.values.first;
    final scheme = ColorScheme.fromSeed(
      seedColor: color,
      brightness: Brightness.dark,
    ).copyWith(surface: panel);
    return MaterialApp(
      title: 'Aura MP',
      debugShowCheckedModeBanner: false,
      themeAnimationDuration: widget.config.enabled('reduceMotion')
          ? Duration.zero
          : kThemeAnimationDuration,
      builder: (context, child) {
        final media = MediaQuery.of(context);
        return MediaQuery(
          data: media.copyWith(
            disableAnimations:
                media.disableAnimations ||
                widget.config.enabled('reduceMotion'),
          ),
          child: child!,
        );
      },
      theme: ThemeData(
        colorScheme: scheme,
        scaffoldBackgroundColor: canvas,
        dividerColor: line,
        inputDecorationTheme: InputDecorationTheme(
          filled: true,
          fillColor: panel,
          contentPadding: const EdgeInsets.symmetric(
            horizontal: 16,
            vertical: 15,
          ),
          border: OutlineInputBorder(
            borderRadius: BorderRadius.circular(14),
            borderSide: const BorderSide(color: line),
          ),
          enabledBorder: OutlineInputBorder(
            borderRadius: BorderRadius.circular(14),
            borderSide: const BorderSide(color: line),
          ),
        ),
        snackBarTheme: const SnackBarThemeData(
          behavior: SnackBarBehavior.floating,
          backgroundColor: Color(0xff302442),
          contentTextStyle: TextStyle(color: Colors.white),
        ),
      ),
      home: Dashboard(
        config: widget.config,
        accent: color,
        onTheme: () => setState(() {}),
      ),
    );
  }
}

class Dashboard extends StatefulWidget {
  const Dashboard({
    super.key,
    required this.config,
    required this.accent,
    required this.onTheme,
  });
  final ConfigService config;
  final Color accent;
  final VoidCallback onTheme;
  @override
  State<Dashboard> createState() => _DashboardState();
}

class _DashboardState extends State<Dashboard> with WidgetsBindingObserver {
  final files = DownloadService();
  final launcher = LaunchService();
  final query = ServerQueryService();
  final statuses = <String, ServerStatus?>{};
  final logs = <String>[];
  final serverSearch = TextEditingController();
  final settingsSearch = TextEditingController();
  final direct = TextEditingController();
  late final TextEditingController nickname, manifest, vacPackage;
  late final Timer timer;
  int screen = 0;
  int fileTab = 0;
  String filter = 'All';
  bool refreshing = false,
      filesReady = false,
      loadingManifest = false,
      picking = false;
  String? storageError;
  bool openingGame = false;
  ConfigService get config => widget.config;
  Color get accent => widget.accent;
  List<Server> get servers => config.servers;
  List<String> get favorites => config.strings('favorites');
  Server get featuredServer =>
      servers.where((s) => s.id == config.string('last')).firstOrNull ??
      servers.first;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
    nickname = TextEditingController(text: config.string('nickname'));
    manifest = TextEditingController(text: config.string('manifest'));
    vacPackage = TextEditingController(text: config.string('vacPackage'));
    unawaited(_initializeStorage());
    unawaited(refreshServers());
    timer = Timer.periodic(
      const Duration(seconds: 30),
      (_) => unawaited(refreshServers()),
    );
  }

  Future<void> _initializeStorage() async {
    try {
      await files.initialize();
      if (!mounted) return;
      setState(() => filesReady = true);
      await refreshManifest(showMessage: false);
      // Repair only previously installed, checksum-pinned resources. New
      // game files still require an explicit first-launch choice below.
      await files.repairInstalled();
    } catch (error) {
      if (mounted) setState(() => storageError = error.toString());
    }
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.resumed && filesReady && files.job == null) {
      unawaited(rescan(showMessage: false));
    }
  }

  Future<void> rescan({bool showMessage = true}) async {
    try {
      await files.scan();
      if (showMessage) toast('Game directory rescanned.');
    } catch (error) {
      toast('Scan failed. $error');
    }
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    timer.cancel();
    for (final controller in [
      serverSearch,
      settingsSearch,
      direct,
      nickname,
      manifest,
      vacPackage,
    ]) {
      controller.dispose();
    }
    files.dispose();
    super.dispose();
  }

  void toast(String message) {
    if (!mounted) return;
    logs.insert(0, '${TimeOfDay.now().format(context)}  $message');
    if (logs.length > 100) logs.removeLast();
    ScaffoldMessenger.of(context)
      ..hideCurrentSnackBar()
      ..showSnackBar(
        SnackBar(content: Text(message)),
        snackBarAnimationStyle: config.enabled('reduceMotion')
            ? AnimationStyle.noAnimation
            : null,
      );
  }

  Future<void> refreshServers() async {
    if (refreshing) return;
    setState(() => refreshing = true);
    final pending = servers.iterator;
    Future<void> worker() async {
      while (mounted && pending.moveNext()) {
        final server = pending.current;
        final status = await query.query(server);
        if (mounted) setState(() => statuses[server.id] = status);
      }
    }

    await Future.wait(List.generate(5, (_) => worker()));
    if (mounted) setState(() => refreshing = false);
  }

  Future<void> refreshManifest({bool showMessage = true}) async {
    if (loadingManifest) return;
    setState(() => loadingManifest = true);
    try {
      await config.set('manifest', manifest.text.trim());
      final success = await files.loadManifest(manifest.text.trim());
      if (showMessage) {
        toast(
          success
              ? 'Package list refreshed.'
              : 'Manifest unavailable. Showing bundled packages.',
        );
      }
    } catch (error) {
      toast('Package list could not be loaded. $error');
    } finally {
      if (mounted) setState(() => loadingManifest = false);
    }
  }

  Future<void> connect(Server server) async {
    if (server.requiresVac) {
      if (openingGame || picking) return;
      const requirement =
          'This server requires the official VAC-enabled Valrise client.';
      if (defaultTargetPlatform != TargetPlatform.android) {
        toast(requirement);
        return;
      }
      setState(() => openingGame = true);
      try {
        final available = await launcher.hasValriseClient(
          vacPackage.text.trim(),
        );
        toast(switch (available) {
          true => 'Configured app detected. Aura MP does not support VAC.',
          false =>
            '$requirement Check its installation and package ID in Settings.',
          null => '$requirement Could not check the configured app.',
        });
      } finally {
        if (mounted) setState(() => openingGame = false);
      }
      return;
    }
    if (server.engine == Engine.mta) {
      await sheet<void>(
        MtaConnection(
          server,
          gameDirectory: filesReady && files.job == null
              ? files.game.path
              : null,
        ),
      );
      return;
    }
    final player = nickname.text.trim();
    if (!RegExp(r'^[a-zA-Z0-9_\[\]().@$=]{3,24}$').hasMatch(player)) {
      toast('Enter a valid SA-MP nickname (3–24 characters) on Home.');
      return;
    }
    if (openingGame || picking) return;
    if (!Platform.isAndroid && !Platform.isIOS) {
      toast('Native gameplay requires Android or iOS.');
      return;
    }
    if (!filesReady || files.job != null) {
      toast('Wait for game storage or the current import to finish.');
      return;
    }
    setState(() => openingGame = true);
    try {
      final directory = files.game.path;
      if (!await launcher.hasGameDirectory(directory)) {
        if (!mounted) return;
        final resources = files.gamePackages;
        final choice = await showDialog<String>(
          context: context,
          builder: (context) => AlertDialog(
            title: const Text('Set up game resources'),
            content: Text(resources.isEmpty
                ? 'No authorized game resource download is configured. You can import your own game files.'
                : 'Download and verify the configured game resources (${resources.fold<double>(0, (sum, p) => sum + p.size).toStringAsFixed(1)} MB), or import your own files.'),
            actions: [
              TextButton(
                onPressed: () => Navigator.pop(context),
                child: const Text('Cancel'),
              ),
              FilledButton(
                onPressed: () => Navigator.pop(context, 'import'),
                child: const Text('Choose folder'),
              ),
              FilledButton(
                onPressed: () => Navigator.pop(context, 'zip'),
                child: const Text('Import ZIPs'),
              ),
              if (resources.isNotEmpty)
                FilledButton(
                  onPressed: () => Navigator.pop(context, 'download'),
                  child: const Text('Download game files'),
                ),
            ],
          ),
        );
        if (choice == null || !mounted) return;
        if (choice == 'download') {
          for (final package in resources) {
            if (!mounted) return;
            await files.install(package: package);
          }
        } else {
          if (!await pick(choice != 'zip')) return;
        }
        if (!mounted) return;
        if (!await launcher.hasGameDirectory(directory)) {
          toast('Aura needs readable IDE, IPL, IMG and COL files to play.');
          return;
        }
      }
      // Native validation catches truncated/corrupt archives before any
      // GameplaySession or Metal resources are allocated.
      var validationError = await launcher.gameDirectoryValidationError(directory);
      while (validationError != null) {
        if (!mounted) return;
        final action = await showDialog<String>(
          context: context,
          barrierDismissible: false,
          builder: (context) => AlertDialog(
            title: const Text('Game resources are not ready'),
            content: Text('$validationError\n\nImport a complete, authorized game folder or retry validation.'),
            actions: [
              TextButton(onPressed: () => Navigator.pop(context, 'return'), child: const Text('Return to Launcher')),
              TextButton(onPressed: () => Navigator.pop(context, 'import'), child: const Text('Import folder')),
              TextButton(onPressed: () => Navigator.pop(context, 'zip'), child: const Text('Import ZIPs')),
              FilledButton(onPressed: () => Navigator.pop(context, 'retry'), child: const Text('Retry')),
            ],
          ),
        );
        if (!mounted || action == 'return' || action == null) return;
        if (action == 'import' || action == 'zip') {
          if (!await pick(action == 'import')) return;
        }
        if (!mounted) return;
        validationError = await launcher.gameDirectoryValidationError(directory);
      }
      if (!mounted) return;
      if (!mounted) return;
      await launcher.online(server, player, directory);
      final recent = [
        server.id,
        ...config.strings('recent').where((id) => id != server.id),
      ].take(6).toList();
      await config.set('recent', recent);
      await config.set('last', server.id);
    } on PlatformException catch (error) {
      toast(error.message ?? 'Could not open native gameplay.');
    } catch (error) {
      toast('Could not open native gameplay. $error');
    } finally {
      if (mounted) setState(() => openingGame = false);
    }
  }

  Future<void> offline() async {
    if (openingGame || picking) return;
    if (!filesReady || files.job != null) {
      toast('Wait for game storage or the current import to finish.');
      return;
    }
    setState(() => openingGame = true);
    try {
      final directory = files.game.path;
      if ((Platform.isAndroid || Platform.isIOS) &&
          await launcher.hasGameDirectory(directory)) {
        final error = await launcher.gameDirectoryValidationError(directory);
        if (error != null) {
          if (mounted) toast(error);
          return;
        }
        await launcher.playImportedWorld(directory);
      } else if (!await launcher.offline()) {
        if (mounted) toast('Import your game ZIPs in Files & Mods to play the Aura world.');
      }
    } on PlatformException catch (error) {
      if (mounted) toast(error.message ?? 'Could not open the imported world.');
    } catch (error) {
      if (mounted) toast('Could not open the imported world. $error');
    } finally {
      if (mounted) setState(() => openingGame = false);
    }
  }

  Future<void> external(String url) async {
    try {
      if (await launchUrl(
        Uri.parse(url),
        mode: LaunchMode.externalApplication,
      )) {
        return;
      }
    } catch (_) {}
    toast('Could not open this link.');
  }

  Widget card(
    Widget child, {
    EdgeInsetsGeometry padding = const EdgeInsets.all(18),
    Gradient? gradient,
  }) => Container(
    decoration: BoxDecoration(
      color: panel,
      gradient: gradient,
      border: Border.all(color: line),
      borderRadius: BorderRadius.circular(14),
    ),
    padding: padding,
    // Keep tile feedback above the card's opaque decoration.
    child: Material(type: MaterialType.transparency, child: child),
  );

  Widget badge(String label, Color color, {bool dot = false}) => Container(
    padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 5),
    decoration: BoxDecoration(
      color: color.withValues(alpha: .14),
      borderRadius: BorderRadius.circular(20),
    ),
    child: Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        if (dot) ...[
          Icon(Icons.circle, size: 6, color: color),
          const SizedBox(width: 6),
        ],
        Text(
          label,
          style: TextStyle(
            fontSize: 11,
            fontWeight: FontWeight.w700,
            color: color,
          ),
        ),
      ],
    ),
  );

  Widget cta(String label, IconData icon, VoidCallback action) => SizedBox(
    width: double.infinity,
    child: DecoratedBox(
      decoration: BoxDecoration(
        gradient: LinearGradient(
          colors: [
            accent,
            accent == accents.values.first
                ? const Color(0xffd946ef)
                : Color.lerp(accent, Colors.white, .25)!,
          ],
        ),
        borderRadius: BorderRadius.circular(40),
        boxShadow: [
          BoxShadow(
            color: accent.withValues(alpha: .24),
            blurRadius: 20,
            offset: const Offset(0, 6),
          ),
        ],
      ),
      child: TextButton.icon(
        onPressed: () {
          if (config.enabled('actionSounds')) {
            unawaited(SystemSound.play(SystemSoundType.click));
          }
          action();
        },
        icon: Icon(icon, size: 19),
        label: Text(label),
        style: TextButton.styleFrom(
          foregroundColor: Colors.white,
          minimumSize: const Size(0, 52),
          textStyle: const TextStyle(
            fontWeight: FontWeight.w800,
            letterSpacing: 1.1,
          ),
        ),
      ),
    ),
  );

  Widget heading(String text) => Padding(
    padding: const EdgeInsets.only(top: 24, bottom: 12),
    child: Text(
      text,
      style: const TextStyle(
        fontSize: 13,
        letterSpacing: 1.7,
        fontWeight: FontWeight.w800,
        color: muted,
      ),
    ),
  );

  @override
  Widget build(BuildContext context) {
    const labels = ['Home', 'Servers', 'Files & Mods', 'Settings'];
    const icons = [
      Icons.grid_view_rounded,
      Icons.dns_outlined,
      Icons.folder_outlined,
      Icons.tune_rounded,
    ];
    return LayoutBuilder(
      builder: (context, constraints) {
        final rail = constraints.maxWidth >= 760;
        final content = Column(
          children: [
            Padding(
              padding: const EdgeInsets.fromLTRB(20, 10, 16, 10),
              child: Row(
                children: [
                  SizedBox.square(
                    dimension: 38,
                    child: CustomPaint(painter: AuraMark(accent)),
                  ),
                  const SizedBox(width: 10),
                  const Text(
                    'Aura MP',
                    style: TextStyle(
                      fontSize: 22,
                      fontWeight: FontWeight.w900,
                      letterSpacing: -.6,
                    ),
                  ),
                  const Spacer(),
                  const Text(
                    'v1.0.0',
                    style: TextStyle(color: muted, fontSize: 12),
                  ),
                  const SizedBox(width: 12),
                  IconButton(
                    tooltip: 'App logs',
                    onPressed: showLogs,
                    icon: const Icon(Icons.receipt_long_outlined),
                  ),
                ],
              ),
            ),
            const Divider(height: 1),
            Expanded(
              child: Center(
                child: ConstrainedBox(
                  constraints: const BoxConstraints(maxWidth: 920),
                  child: KeyedSubtree(
                    key: ValueKey(screen),
                    child: switch (screen) {
                      0 => home(),
                      1 => serverScreen(),
                      2 => fileScreen(),
                      _ => settings(),
                    },
                  ),
                ),
              ),
            ),
          ],
        );
        return Scaffold(
          body: SafeArea(
            child: rail
                ? Row(
                    children: [
                      NavigationRail(
                        minWidth: 92,
                        backgroundColor: panel,
                        selectedIndex: screen,
                        labelType: NavigationRailLabelType.all,
                        onDestinationSelected: selectScreen,
                        destinations: List.generate(
                          labels.length,
                          (i) => NavigationRailDestination(
                            icon: Icon(icons[i]),
                            label: Text(labels[i]),
                          ),
                        ),
                      ),
                      const VerticalDivider(width: 1),
                      Expanded(child: content),
                    ],
                  )
                : content,
          ),
          bottomNavigationBar: rail
              ? null
              : NavigationBar(
                  height: 67,
                  backgroundColor: panel,
                  selectedIndex: screen,
                  onDestinationSelected: selectScreen,
                  destinations: List.generate(
                    labels.length,
                    (i) => NavigationDestination(
                      icon: Icon(icons[i]),
                      label: labels[i],
                    ),
                  ),
                ),
        );
      },
    );
  }

  void selectScreen(int index) {
    if (index == screen) return;
    if (config.enabled('haptics')) {
      unawaited(HapticFeedback.selectionClick());
    }
    setState(() => screen = index);
  }

  Widget page(List<Widget> items) => ListView(
    padding: const EdgeInsets.fromLTRB(20, 20, 20, 28),
    children: items,
  );

  Widget home() {
    final server = featuredServer;
    final live = statuses[server.id];
    final recent = config.strings('recent');
    final list = servers.toList()
      ..sort((a, b) {
        final first = recent.indexOf(a.id);
        final second = recent.indexOf(b.id);
        return (first < 0 ? recent.length + servers.indexOf(a) : first)
            .compareTo(
              second < 0 ? recent.length + servers.indexOf(b) : second,
            );
      });
    return page([
      const Text(
        'Your multiplayer hub',
        style: TextStyle(
          fontSize: 30,
          fontWeight: FontWeight.w900,
          letterSpacing: -1,
        ),
      ),
      const SizedBox(height: 5),
      const Text(
        'Browse SA-MP and MTA:SA servers.',
        style: TextStyle(color: muted),
      ),
      const SizedBox(height: 20),
      TextField(
        controller: nickname,
        maxLength: 24,
        onChanged: (value) => unawaited(config.set('nickname', value)),
        decoration: const InputDecoration(
          labelText: 'Player nickname',
          prefixIcon: Icon(Icons.person_outline),
          counterText: '',
        ),
      ),
      const SizedBox(height: 16),
      card(
        Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Expanded(
                  child: Text(
                    config.string('last').isEmpty
                        ? 'FEATURED SERVER'
                        : 'LAST PLAYED',
                    style: const TextStyle(
                      fontSize: 11,
                      letterSpacing: 1.6,
                      color: muted,
                      fontWeight: FontWeight.bold,
                    ),
                  ),
                ),
                badge(
                  live != null
                      ? 'Online'
                      : statuses.containsKey(server.id)
                      ? 'No response'
                      : 'Querying',
                  live != null ? green : muted,
                  dot: true,
                ),
              ],
            ),
            const SizedBox(height: 12),
            serverTitle(
              server,
              const TextStyle(
                fontSize: 26,
                fontWeight: FontWeight.w900,
                letterSpacing: -.6,
              ),
            ),
            const SizedBox(height: 4),
            Text(
              '${server.engine.label}  ·  ${server.address}',
              style: const TextStyle(color: muted, fontSize: 12),
            ),
            const SizedBox(height: 18),
            Row(
              children: [
                const Icon(Icons.group_outlined, size: 17, color: muted),
                const SizedBox(width: 8),
                Text(
                  live == null ? '— / —' : '${live.players} / ${live.capacity}',
                ),
                const Spacer(),
                const Icon(Icons.network_check, size: 17, color: muted),
                const SizedBox(width: 6),
                Text(live == null ? '— ms' : '${live.ping} ms'),
              ],
            ),
            const SizedBox(height: 9),
            LinearProgressIndicator(
              value: live == null || live.capacity == 0
                  ? 0
                  : (live.players / live.capacity).clamp(0, 1),
              backgroundColor: line,
              color: accent,
              minHeight: 5,
              borderRadius: BorderRadius.circular(6),
            ),
            const SizedBox(height: 21),
            cta(
              server.engine == Engine.mta ? 'MTA CONNECTION' : 'PLAY ONLINE',
              server.engine == Engine.mta ? Icons.link : Icons.play_arrow_rounded,
              () => connect(server),
            ),
            const SizedBox(height: 9),
            SizedBox(
              width: double.infinity,
              child: OutlinedButton.icon(
                onPressed: offline,
                icon: const Icon(Icons.sports_esports_outlined, size: 17),
                label: const Text('Play offline'),
              ),
            ),
          ],
        ),
        gradient: LinearGradient(
          begin: Alignment.topLeft,
          end: Alignment.bottomRight,
          colors: [
            Color.alphaBlend(accent.withValues(alpha: .17), panel),
            panel,
          ],
        ),
      ),
      heading('JUMP BACK IN'),
      ...list.take(6).map(serverTile),
      heading('QUICK ACTIONS'),
      Wrap(
        spacing: 8,
        runSpacing: 8,
        children: [
          ActionChip(
            avatar: const Icon(Icons.help_outline),
            label: const Text('Help'),
            onPressed: showHelp,
          ),
          ActionChip(
            avatar: const Icon(Icons.forum_outlined),
            label: const Text('Discord'),
            onPressed: () => external('https://discord.gg/omp'),
          ),
          ActionChip(
            avatar: const Icon(Icons.send_outlined),
            label: const Text('Telegram'),
            onPressed: () => external('https://t.me/samp'),
          ),
          ActionChip(
            avatar: const Icon(Icons.language),
            label: const Text('Website'),
            onPressed: () => external('https://open.mp/'),
          ),
          ActionChip(
            avatar: const Icon(Icons.receipt_long_outlined),
            label: const Text('App Logs'),
            onPressed: showLogs,
          ),
          ActionChip(
            avatar: const Icon(Icons.info_outline),
            label: const Text('About'),
            onPressed: () => showAboutDialog(
              context: context,
              applicationName: 'Aura MP',
              applicationVersion: '1.0.0',
              children: const [
                Text(
                  'Mobile server browser and game files manager for open.mp, SA-MP and MTA:SA.',
                ),
              ],
            ),
          ),
        ],
      ),
    ]);
  }

  void showHelp() => showDialog<void>(
    context: context,
    builder: (dialog) => AlertDialog(
      title: const Text('Help'),
      content: const Text(
        'Set your nickname, add a server or choose one from the list, then tap Connect. Aura opens SA-MP gameplay with your imported GTA San Andreas files. MTA supports live queries and an opt-in companion world where the server operator has installed the Aura resource. Ordinary MTA client admission is not supported. Import your game files from Files & Mods.',
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.pop(dialog),
          child: const Text('Close'),
        ),
      ],
    ),
  );

  void showLogs() => showDialog<void>(
    context: context,
    builder: (dialog) => AlertDialog(
      title: const Text('App logs'),
      content: SizedBox(
        width: 420,
        child: SingleChildScrollView(
          child: SelectableText(
            logs.isEmpty
                ? 'No activity recorded in this session.'
                : logs.join('\n'),
          ),
        ),
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.pop(dialog),
          child: const Text('Close'),
        ),
      ],
    ),
  );

  Widget serverTitle(Server server, TextStyle style, {bool singleLine = false}) {
    final name = Text(
      server.name,
      maxLines: singleLine ? 1 : null,
      overflow: singleLine ? TextOverflow.ellipsis : null,
      style: style,
    );
    if (!server.requiresVac) return name;
    return Row(
      children: [
        Flexible(child: name),
        const SizedBox(width: 8),
        Semantics(
          label: 'Valrise Anti-Cheat required',
          excludeSemantics: true,
          child: badge('VAC', muted),
        ),
      ],
    );
  }

  Widget serverTile(Server server) {
    final live = statuses[server.id];
    final saved = favorites.contains(server.id);
    return Padding(
      padding: const EdgeInsets.only(bottom: 8),
      child: card(
        ListTile(
          contentPadding: const EdgeInsets.only(left: 12, right: 3),
          leading: Container(
            width: 38,
            height: 38,
            decoration: BoxDecoration(
              color: accent.withValues(alpha: .15),
              borderRadius: BorderRadius.circular(10),
            ),
            child: Icon(
              server.engine == Engine.samp ? Icons.bolt : Icons.flag_outlined,
              color: Theme.of(context).colorScheme.primary,
              size: 20,
            ),
          ),
          title: serverTitle(
            server,
            const TextStyle(fontWeight: FontWeight.w700),
            singleLine: true,
          ),
          subtitle: Text(
            '${server.engine.label}  ·  ${live == null ? (statuses.containsKey(server.id) ? 'No response' : 'Querying…') : '${live.players}/${live.capacity}  ·  ${live.ping} ms'}',
            maxLines: 1,
            overflow: TextOverflow.ellipsis,
            style: const TextStyle(color: muted, fontSize: 12),
          ),
          onTap: () => details(server),
          trailing: IconButton(
            tooltip: saved ? 'Remove favorite' : 'Save favorite',
            icon: Icon(
              saved ? Icons.star_rounded : Icons.star_border_rounded,
              color: saved ? amber : muted,
            ),
            onPressed: () {
              final next = favorites;
              saved ? next.remove(server.id) : next.add(server.id);
              setState(() => unawaited(config.set('favorites', next)));
            },
          ),
        ),
        padding: EdgeInsets.zero,
      ),
    );
  }

  Widget serverScreen() {
    final search = serverSearch.text.trim().toLowerCase();
    final matches = servers.where(
      (server) =>
          (filter == 'All' ||
              (filter == 'Saved' && favorites.contains(server.id)) ||
              filter == server.engine.label) &&
          '${server.name} ${server.address} ${statuses[server.id]?.name ?? ''}'
              .toLowerCase()
              .contains(search),
    );
    return page([
      Row(
        children: [
          const Expanded(
            child: Text(
              'Servers',
              style: TextStyle(fontSize: 30, fontWeight: FontWeight.w900),
            ),
          ),
          IconButton(
            onPressed: refreshing ? null : refreshServers,
            tooltip: 'Refresh server status',
            icon: const Icon(Icons.refresh),
          ),
        ],
      ),
      const SizedBox(height: 14),
      TextField(
        controller: serverSearch,
        onChanged: (_) => setState(() {}),
        decoration: const InputDecoration(
          labelText: 'Search servers',
          prefixIcon: Icon(Icons.search),
        ),
      ),
      const SizedBox(height: 12),
      Wrap(
        spacing: 7,
        runSpacing: 5,
        children: ['All', 'Saved', 'SA-MP', 'MTA']
            .map(
              (name) => FilterChip(
                label: Text(name),
                selected: filter == name,
                onSelected: (_) => setState(() => filter = name),
              ),
            )
            .toList(),
      ),
      const SizedBox(height: 10),
      OutlinedButton.icon(
        onPressed: addServer,
        icon: const Icon(Icons.add),
        label: const Text('Add a server'),
      ),
      const SizedBox(height: 12),
      if (matches.isEmpty) card(const Text('No servers match this filter.')),
      ...matches.map(serverTile),
    ]);
  }

  Future<T?> sheet<T>(Widget child) => showModalBottomSheet<T>(
    context: context,
    isScrollControlled: true,
    useSafeArea: true,
    showDragHandle: true,
    constraints: const BoxConstraints(maxWidth: 640),
    builder: (context) => SafeArea(
      top: false,
      child: SingleChildScrollView(
        padding: EdgeInsets.fromLTRB(
          22,
          0,
          22,
          22 + MediaQuery.viewInsetsOf(context).bottom,
        ),
        child: child,
      ),
    ),
  );

  Future<void> addServer() async {
    final server = await sheet<Server>(AddServer(existing: servers));
    if (server == null || !mounted) return;
    final custom = [
      ...servers.skip(featured.length),
      server,
    ].map((s) => s.toJson()).toList();
    await config.set('servers', custom);
    if (!mounted) return;
    setState(() {
      filter = 'All';
      serverSearch.clear();
    });
    toast('Added ${server.name}.');
    final live = await query.query(server);
    if (mounted) setState(() => statuses[server.id] = live);
  }

  Future<void> details(Server server) async {
    final request = query.query(server, includeRules: true);
    await sheet<void>(
      FutureBuilder<ServerStatus?>(
        future: request,
        builder: (context, snapshot) {
          final live = snapshot.connectionState == ConnectionState.done
              ? snapshot.data
              : statuses[server.id];
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              serverTitle(
                server,
                const TextStyle(
                  fontSize: 24,
                  fontWeight: FontWeight.w900,
                ),
              ),
              if (live != null && live.name != server.name)
                Text(live.name, style: const TextStyle(color: muted)),
              Align(
                alignment: Alignment.centerLeft,
                child: TextButton.icon(
                  icon: const Icon(Icons.copy, size: 16),
                  label: Text(server.address),
                  onPressed: () async {
                    await Clipboard.setData(
                      ClipboardData(text: server.address),
                    );
                    toast('Server address copied.');
                  },
                ),
              ),
              if (snapshot.connectionState != ConnectionState.done)
                const LinearProgressIndicator(),
              if (snapshot.connectionState == ConnectionState.done &&
                  live == null)
                const Padding(
                  padding: EdgeInsets.only(bottom: 8),
                  child: Text(
                    'No response to the UDP query.',
                    style: TextStyle(color: muted),
                  ),
                ),
              card(
                Column(
                  children: [
                    detail(
                      'Players',
                      live == null
                          ? 'Unavailable'
                          : '${live.players} / ${live.capacity}',
                    ),
                    detail(
                      'Ping',
                      live == null ? 'Unavailable' : '${live.ping} ms',
                    ),
                    detail('Gamemode', live?.mode ?? 'Unavailable'),
                    detail('Language', live?.language ?? 'Unavailable'),
                    detail(
                      'Password',
                      live == null
                          ? 'Unavailable'
                          : live.password
                          ? 'Required'
                          : 'Open',
                    ),
                  ],
                ),
              ),
              heading('SERVER RULES'),
              if (live == null || live.rules.isEmpty)
                const Text('No rules reported.', style: TextStyle(color: muted))
              else
                card(
                  Column(
                    children: live.rules.entries
                        .map((rule) => detail(rule.key, rule.value))
                        .toList(),
                  ),
                ),
              const SizedBox(height: 18),
              cta('CONNECT', Icons.play_arrow_rounded, () {
                Navigator.pop(context);
                unawaited(connect(server));
              }),
            ],
          );
        },
      ),
    );
  }

  Widget detail(String label, String value) => Padding(
    padding: const EdgeInsets.symmetric(vertical: 5),
    child: Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Expanded(
          child: Text(label, style: const TextStyle(color: muted)),
        ),
        const SizedBox(width: 10),
        Expanded(flex: 2, child: Text(value, textAlign: TextAlign.end)),
      ],
    ),
  );

  Widget fileScreen() => ListenableBuilder(
    listenable: files,
    builder: (context, _) => page([
      const Text(
        'Files & Mods',
        style: TextStyle(fontSize: 30, fontWeight: FontWeight.w900),
      ),
      const SizedBox(height: 12),
      Wrap(
        spacing: 8,
        children: ['Game', 'Mods', 'Downloads'].indexed
            .map(
              (item) => ChoiceChip(
                label: Text(item.$2),
                selected: fileTab == item.$1,
                onSelected: (_) => setState(() => fileTab = item.$1),
              ),
            )
            .toList(),
      ),
      const SizedBox(height: 16),
      if (storageError != null)
        card(Text('Storage could not be opened. $storageError'))
      else if (!filesReady)
        const LinearProgressIndicator()
      else
        ...switch (fileTab) {
          0 => gameTab(),
          1 => modsTab(),
          _ => downloadsTab(),
        },
    ]),
  );

  List<Widget> gameTab() {
    final ready = files.found.length == DownloadService.requiredFolders.length;
    return [
      card(
        Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            badge(
              ready ? 'Files Ready' : files.hasFlatNativeMap ? 'Native Map Imported' : 'Standalone Mode',
              ready || files.hasFlatNativeMap ? green : amber,
              dot: true,
            ),
            const SizedBox(height: 10),
            const Text(
              'Game directory',
              style: TextStyle(fontSize: 20, fontWeight: FontWeight.w800),
            ),
            const SizedBox(height: 4),
            SelectableText(
              files.game.path,
              style: const TextStyle(color: muted, fontSize: 12),
            ),
            const SizedBox(height: 12),
            if (files.hasFlatNativeMap)
              const Text('Native map files detected. Optional original folders may be absent; gameplay validates the imported files.'),
            if (!files.hasFlatNativeMap) ...DownloadService.requiredFolders.map(
              (name) => Row(
                children: [
                  Icon(
                    files.found.contains(name)
                        ? Icons.check_circle_outline
                        : Icons.remove_circle_outline,
                    color: files.found.contains(name) ? green : muted,
                    size: 18,
                  ),
                  const SizedBox(width: 9),
                  Expanded(
                    child: Padding(
                      padding: const EdgeInsets.symmetric(vertical: 4),
                      child: Text(name),
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
      const SizedBox(height: 12),
      Wrap(
        spacing: 8,
        runSpacing: 8,
        children: [
          OutlinedButton.icon(
            onPressed: files.job == null && !picking ? () => pick(true) : null,
            icon: const Icon(Icons.folder_open_outlined),
            label: const Text('Import folder'),
          ),
          OutlinedButton.icon(
            onPressed: files.job == null && !picking ? () => pick(false) : null,
            icon: const Icon(Icons.archive_outlined),
            label: const Text('Import ZIPs'),
          ),
          if (Platform.isAndroid || Platform.isIOS)
            OutlinedButton.icon(
              onPressed: files.job == null && !picking
                  ? openModelPreview
                  : null,
              icon: const Icon(Icons.view_in_ar_outlined),
              label: const Text('Preview DFF + TXD'),
            ),
          if (Platform.isAndroid || Platform.isIOS)
            OutlinedButton.icon(
              onPressed: files.job == null && !picking
                  ? () => openModelPreview(world: true)
                  : null,
              icon: const Icon(Icons.map_outlined),
              label: const Text('Preview map section'),
            ),
          if (Platform.isAndroid || Platform.isIOS)
            OutlinedButton.icon(
              onPressed: files.job == null && !picking && !openingGame
                  ? offline : null,
              icon: const Icon(Icons.public),
              label: const Text('Play imported world'),
            ),
          if (Platform.isAndroid || Platform.isIOS)
            OutlinedButton.icon(
              onPressed: files.job == null && !picking ? openGameplay : null,
              icon: const Icon(Icons.sports_esports_outlined),
              label: const Text('Play map section (experimental)'),
            ),
          IconButton(
            onPressed: files.job == null ? rescan : null,
            tooltip: 'Rescan game directory',
            icon: const Icon(Icons.refresh),
          ),
        ],
      ),
      if (files.job != null) progress(files.job!),
    ];
  }

  Future<void> openGameplay() async {
    setState(() => picking = true);
    try {
      final args = <String, Object>{};
      for (final format in ['ide', 'ipl', 'img', 'col']) {
        if (!mounted) return;
        final selected = await FilePicker.platform.pickFiles(
          dialogTitle: 'Select ${format.toUpperCase()} assets',
          type: FileType.custom,
          allowedExtensions: [format],
          allowMultiple: format == 'col',
        );
        if (selected == null || !mounted) return;
        final limit = format == 'col' ? 32 : 16;
        if (selected.files.isEmpty || selected.files.length > 32 ||
            selected.files.any((f) => f.path == null || f.size <= 0 ||
                (format != 'img' && f.size > limit * 1024 * 1024))) {
          throw const FormatException('Invalid gameplay assets.');
        }
        if (format == 'col') {
          args['cols'] = selected.files.map((f) => f.path!).toList();
        } else {
          args[format] = selected.files.single.path!;
        }
      }
      if (!mounted) return;
      final withCharacter = await showDialog<bool>(
        context: context,
        builder: (context) => AlertDialog(
          title: const Text('Player model'),
          content: const Text('Optionally select a local DFF and TXD character.'),
          actions: [
            TextButton(onPressed: () => Navigator.pop(context, false), child: const Text('Skip')),
            TextButton(onPressed: () => Navigator.pop(context, true), child: const Text('Select')),
          ],
        ),
      );
      if (!mounted || withCharacter == null) return;
      if (withCharacter) {
        for (final format in ['dff', 'txd']) {
          final file = (await FilePicker.platform.pickFiles(
            type: FileType.custom, allowedExtensions: [format],
            dialogTitle: 'Select character ${format.toUpperCase()}',
          ))?.files.single;
          if (!mounted || file == null) return;
          if (file.path == null || file.size <= 0 ||
              file.size > (format == 'dff' ? 16 : 32) * 1024 * 1024) {
            throw const FormatException('Invalid character asset.');
          }
          args[format == 'dff' ? 'characterDff' : 'characterTxd'] = file.path!;
        }
      }
      if (!mounted) return;
      if (withCharacter) {
        final animate = await showDialog<bool>(
          context: context,
          builder: (context) => AlertDialog(
            title: const Text('Character animation'),
            content: const Text('Select a compatible local ped.ifp animation pack, or use a static model.'),
            actions: [
              TextButton(onPressed: () => Navigator.pop(context, false), child: const Text('Static')),
              TextButton(onPressed: () => Navigator.pop(context, true), child: const Text('Select IFP')),
            ],
          ),
        );
        if (!mounted || animate == null) return;
        if (animate) {
          final file = (await FilePicker.platform.pickFiles(
            type: FileType.custom, allowedExtensions: ['ifp'],
          ))?.files.single;
          if (!mounted || file == null) return;
          if (file.path == null || file.size <= 0 || file.size > 32 * 1024 * 1024) {
            throw const FormatException('Invalid IFP asset.');
          }
          args['characterIfp'] = file.path!;
        }
      }
      if (!mounted) return;
      final withVehicle = await showDialog<bool>(
        context: context,
        builder: (context) => AlertDialog(
          title: const Text('Test vehicle'),
          content: const Text('Optionally spawn a local DFF/TXD vehicle near the player.'),
          actions: [
            TextButton(onPressed: () => Navigator.pop(context, false), child: const Text('Skip')),
            TextButton(onPressed: () => Navigator.pop(context, true), child: const Text('Select')),
          ],
        ),
      );
      if (!mounted || withVehicle == null) return;
      if (withVehicle) {
        for (final format in ['dff', 'txd']) {
          final file = (await FilePicker.platform.pickFiles(
            dialogTitle: 'Select vehicle ${format.toUpperCase()}',
            type: FileType.custom, allowedExtensions: [format],
          ))?.files.single;
          if (!mounted || file == null) return;
          if (file.path == null || file.size <= 0 ||
              file.size > (format == 'dff' ? 16 : 32) * 1024 * 1024) {
            throw const FormatException('Invalid vehicle asset.');
          }
          args[format == 'dff' ? 'vehicleDff' : 'vehicleTxd'] = file.path!;
        }
      }
      if (!mounted) return;
      final spawn = await showDialog<List<double>>(
        context: context,
        builder: (context) => const GameplaySpawnDialog(),
      );
      if (spawn == null || !mounted) return;
      args.addAll({'x': spawn[0], 'y': spawn[1], 'z': spawn[2],
        'interior': spawn[3].toInt()});
      await const MethodChannel('com.auramp.launcher/client')
          .invokeMethod<void>('playWorld', args);
    } catch (error) {
      if (mounted) toast('Could not open gameplay. $error');
    } finally {
      if (mounted) setState(() => picking = false);
    }
  }

  Future<void> openModelPreview({bool world = false}) async {
    setState(() => picking = true);
    try {
      final paths = <String, String>{};
      for (final format in world ? ['ide', 'ipl', 'img'] : ['dff', 'txd']) {
        if (!mounted) return;
        final file = (await FilePicker.platform.pickFiles(
          dialogTitle: 'Select a ${format.toUpperCase()} file',
          type: FileType.custom,
          allowedExtensions: [format],
        ))?.files.single;
        if (file == null || !mounted) return;
        final path = file.path;
        if (path == null ||
            file.size <= 0 ||
            (format != 'img' && file.size > (world ? 16 : 64) * 1024 * 1024)) {
          throw const FormatException(
            'Choose readable local assets within the preview size limits.',
          );
        }
        paths[format] = path;
      }
      const bridge = MethodChannel('com.auramp.launcher/client');
      await bridge.invokeMethod<void>(
        world ? 'previewWorld' : 'preview',
        paths,
      );
    } catch (error) {
      toast('Could not open native preview. $error');
    } finally {
      if (mounted) setState(() => picking = false);
    }
  }

  Future<bool> pick(bool folder) async {
    setState(() => picking = true);
    Directory? stagedFolder;
    try {
      if (folder) {
        const bridge = MethodChannel('com.auramp.launcher/client');
        final path = await bridge.invokeMethod<String>('folder');
        if (path == null) return false;
        stagedFolder = Directory(path);
        if (!mounted) return false;
        return await runInstall(path: path, folder: true);
      } else {
        final selection = await FilePicker.platform.pickFiles(
          type: FileType.custom,
          allowedExtensions: ['zip'],
          allowMultiple: true,
        );
        if (selection == null || !mounted) return false;
        final paths = selection.files.map((file) => file.path).toList();
        if (paths.any((path) => path == null || path.isEmpty)) {
          throw const FormatException('Select readable local ZIP archives.');
        }
        // All parts merge into the same game directory; stop immediately on a
        // failed or cancelled part instead of silently skipping it.
        await files.installLocalArchives(paths.cast<String>());
        if (mounted) toast('${paths.length} ZIP archive(s) imported.');
        return true;
      }
    } on DioException catch (error) {
      if (mounted) {
        toast(
          CancelToken.isCancel(error)
              ? 'Import cancelled. Completed archives are retained.'
              : 'Import failed. ${error.message ?? error.type.name}',
        );
      }
    } catch (error) {
      toast('Could not import the selected files. $error');
    } finally {
      if (stagedFolder != null) {
        try {
          await stagedFolder.delete(recursive: true);
        } on FileSystemException catch (error) {
          toast('Temporary files could not be removed. ${error.message}');
        }
      }
      if (mounted) setState(() => picking = false);
    }
    return false;
  }

  List<Widget> modsTab() => [
    if (files.mods.isEmpty)
      card(
        const Text(
          'No mod folders found. Import a game folder or ZIP with mods inside modloader.',
        ),
      ),
    ...files.mods.entries.map(
      (mod) => Padding(
        padding: const EdgeInsets.only(bottom: 8),
        child: card(
          SwitchListTile(
            title: Text(mod.key),
            subtitle: Text(mod.value ? 'Enabled' : 'Disabled'),
            value: mod.value,
            onChanged: files.job != null
                ? null
                : (value) async {
                    try {
                      await files.toggle(mod.key, value);
                    } catch (error) {
                      toast('Could not move the mod. $error');
                    }
                  },
          ),
          padding: EdgeInsets.zero,
        ),
      ),
    ),
  ];

  List<Widget> downloadsTab() => [
    card(
      Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          const Text(
            'Quick install',
            style: TextStyle(fontSize: 19, fontWeight: FontWeight.w800),
          ),
          const SizedBox(height: 10),
          TextField(
            controller: direct,
            keyboardType: TextInputType.url,
            decoration: const InputDecoration(
              labelText: 'Direct .zip URL',
              prefixIcon: Icon(Icons.link),
            ),
          ),
          const SizedBox(height: 12),
          FilledButton.icon(
            onPressed: files.job == null
                ? () => runInstall(url: direct.text.trim())
                : null,
            icon: const Icon(Icons.download),
            label: const Text('Install'),
          ),
        ],
      ),
    ),
    if (files.job case final job?
        when !files.packages.any((package) => package.id == job.packageId))
      progress(job),
    heading('PACKAGES'),
    if (loadingManifest) const LinearProgressIndicator(),
    if (!loadingManifest && files.packages.isEmpty)
      card(const Text('No packages for this platform.')),
    ...files.packages.map((package) {
      final previous = files.installed[package.id];
      return Padding(
        padding: const EdgeInsets.only(bottom: 9),
        child: card(
          Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                package.name,
                style: const TextStyle(
                  fontSize: 17,
                  fontWeight: FontWeight.w800,
                ),
              ),
              const SizedBox(height: 5),
              Text(
                'v${package.version}  ·  ${package.size.toStringAsFixed(package.size < .01 ? 4 : 2)} MB',
                style: const TextStyle(color: muted),
              ),
              if (package.description.isNotEmpty)
                Padding(
                  padding: const EdgeInsets.only(top: 6),
                  child: Text(package.description),
                ),
              const SizedBox(height: 8),
              if (files.job case final job? when job.packageId == package.id)
                progress(job, insideCard: true)
              else
                FilledButton.tonal(
                  onPressed: files.job != null || previous == package.version
                      ? null
                      : () => runInstall(package: package),
                  child: Text(
                    previous == package.version
                        ? 'Installed'
                        : previous == null
                        ? 'Install'
                        : 'Update',
                  ),
                ),
            ],
          ),
        ),
      );
    }),
  ];

  Widget progress(DownloadJob job, {bool insideCard = false}) {
    final content = Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Row(
          mainAxisAlignment: MainAxisAlignment.end,
          children: [
            if (!insideCard)
              Expanded(
                child: Text(
                  job.label,
                  style: const TextStyle(fontWeight: FontWeight.w800),
                ),
              ),
            TextButton(
              onPressed: job.canCancel
                  ? () => job.cancel.cancel('Cancelled by user')
                  : null,
              child: const Text('Cancel'),
            ),
          ],
        ),
        LinearProgressIndicator(value: job.progress),
        const SizedBox(height: 8),
        Text(
          [
            job.phase,
            if (job.progress != null) '${(job.progress! * 100).floor()}%',
            if (job.phase == 'Downloading')
              '${job.speed.toStringAsFixed(2)} MB/s',
          ].join('  ·  '),
          style: const TextStyle(color: muted),
        ),
      ],
    );
    return insideCard
        ? content
        : Padding(
            padding: const EdgeInsets.only(top: 12),
            child: card(content),
          );
  }

  Future<bool> runInstall({
    Package? package,
    String? url,
    String? path,
    bool folder = false,
  }) async {
    try {
      await files.install(
        package: package,
        url: url,
        path: path,
        folder: folder,
      );
      toast(package == null ? 'Files imported.' : '${package.name} installed.');
      return true;
    } on DioException catch (error) {
      toast(
        CancelToken.isCancel(error)
            ? 'Installation cancelled.'
            : 'Download failed. ${error.message ?? error.type.name}',
      );
    } catch (error) {
      toast('Installation failed. $error');
    }
    return false;
  }

  Widget preference(String key, String label, String description) => card(
    SwitchListTile(
      title: Text(label),
      subtitle: Text(description),
      value: config.enabled(key),
      onChanged: (value) {
        unawaited(config.set(key, value));
        widget.onTheme();
      },
    ),
    padding: EdgeInsets.zero,
  );

  Widget settings() {
    final term = settingsSearch.text.trim().toLowerCase();
    bool show(String words) => words.toLowerCase().contains(term);
    final android = defaultTargetPlatform == TargetPlatform.android;
    final version = config.string('version', '0.3.7');
    const versions = ['0.3.7', '0.3.7-R5', '0.3.DL', 'MTA 1.6'];
    final sections = <(String, String, Widget)>[
      (
        'General',
        'Reset Defaults',
        card(
          ListTile(
            title: const Text('Reset defaults'),
            subtitle: const Text(
              'Clear launcher preferences and saved servers.',
            ),
            contentPadding: EdgeInsets.zero,
            trailing: const Icon(Icons.restart_alt),
            onTap: reset,
          ),
        ),
      ),
      (
        'Gameplay',
        'Play offline GTA San Andreas',
        card(
          ListTile(
            title: const Text('Play offline'),
            subtitle: const Text('Play the imported Aura world, or open GTA: San Andreas on Android if installed.'),
            contentPadding: EdgeInsets.zero,
            trailing: const Icon(Icons.open_in_new),
            onTap: offline,
          ),
        ),
      ),
      (
        'Multiplayer',
        android
            ? 'Client version Package Manifest URL Refresh Official VAC Client Package ID Valrise'
            : 'Client version Package Manifest URL Refresh',
        card(
          Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              DropdownButtonFormField<String>(
                initialValue: versions.contains(version)
                    ? version
                    : versions.first,
                key: ValueKey(version),
                decoration: const InputDecoration(
                  labelText: 'Preferred client version',
                ),
                items: versions
                    .map(
                      (value) =>
                          DropdownMenuItem(value: value, child: Text(value)),
                    )
                    .toList(),
                onChanged: (value) {
                  if (value != null) {
                    setState(() => unawaited(config.set('version', value)));
                  }
                },
              ),
              const SizedBox(height: 8),
              const Text(
                'The installed client controls its actual protocol version.',
                style: TextStyle(color: muted, fontSize: 12),
              ),
              if (android) ...[
                const SizedBox(height: 14),
                TextFormField(
                  controller: vacPackage,
                  autocorrect: false,
                  enableSuggestions: false,
                  maxLength: 255,
                  decoration: const InputDecoration(
                    labelText: 'Official VAC Client Package ID',
                    helperText:
                        'Checks app availability only. Aura cannot verify VAC.',
                    helperMaxLines: 2,
                    counterText: '',
                  ),
                  autovalidateMode: AutovalidateMode.onUserInteraction,
                  validator: (value) {
                    final id = value?.trim() ?? '';
                    return id.isEmpty || LaunchService.validPackageId(id)
                        ? null
                        : 'Enter an Android package ID.';
                  },
                  onChanged: (value) =>
                      unawaited(config.set('vacPackage', value.trim())),
                ),
              ],
              const SizedBox(height: 14),
              TextField(
                controller: manifest,
                keyboardType: TextInputType.url,
                decoration: const InputDecoration(
                  labelText: 'Package Manifest URL',
                ),
              ),
              const SizedBox(height: 8),
              OutlinedButton.icon(
                onPressed: loadingManifest ? null : refreshManifest,
                icon: const Icon(Icons.refresh),
                label: const Text('Refresh'),
              ),
            ],
          ),
        ),
      ),
      (
        'Graphics',
        'Reduce launcher motion animations',
        preference(
          'reduceMotion',
          'Reduce launcher motion',
          'Use fewer interface and notification animations.',
        ),
      ),
      (
        'Audio',
        'Action sounds audio play connect',
        preference(
          'actionSounds',
          'Action sounds',
          'Play a system click when you tap Play Online or Connect.',
        ),
      ),
      (
        'Controls',
        'Navigation haptics vibration feedback',
        preference(
          'haptics',
          'Navigation haptics',
          'Use system haptic feedback when switching screens.',
        ),
      ),
      (
        'Interface',
        'Accent Neon Violet Electric Blue Emerald Amber Crimson Cyan',
        card(
          Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              const Text(
                'Accent color',
                style: TextStyle(fontWeight: FontWeight.bold, fontSize: 16),
              ),
              const SizedBox(height: 10),
              Wrap(
                spacing: 8,
                runSpacing: 6,
                children: accents.entries
                    .map(
                      (choice) => ChoiceChip(
                        avatar: Icon(
                          Icons.circle,
                          size: 15,
                          color: choice.value,
                        ),
                        selected: accent == choice.value,
                        label: Text(choice.key),
                        onSelected: (_) {
                          unawaited(config.set('accent', choice.key));
                          widget.onTheme();
                        },
                      ),
                    )
                    .toList(),
              ),
            ],
          ),
        ),
      ),
    ];
    final visible = sections
        .where((entry) => show('${entry.$1} ${entry.$2}'))
        .toList();
    return page([
      const Text(
        'Settings',
        style: TextStyle(fontSize: 30, fontWeight: FontWeight.w900),
      ),
      const SizedBox(height: 14),
      TextField(
        controller: settingsSearch,
        onChanged: (_) => setState(() {}),
        decoration: const InputDecoration(
          labelText: 'Search settings',
          prefixIcon: Icon(Icons.search),
        ),
      ),
      if (visible.isEmpty)
        const Padding(
          padding: EdgeInsets.only(top: 20),
          child: Text('No settings match your search.'),
        ),
      for (final (name, _, body) in visible) ...[
        heading(name.toUpperCase()),
        body,
      ],
    ]);
  }

  Future<void> reset() async {
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (dialog) => AlertDialog(
        title: const Text('Reset defaults?'),
        content: const Text(
          'This clears saved servers, favorites and preferences. Game files and installed packages stay on the device.',
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(dialog, false),
            child: const Text('Cancel'),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(dialog, true),
            child: const Text('Reset'),
          ),
        ],
      ),
    );
    if (confirmed != true || !mounted) return;
    await config.reset();
    if (!mounted) return;
    nickname.clear();
    manifest.clear();
    vacPackage.clear();
    widget.onTheme();
    await refreshManifest(showMessage: false);
    toast('Defaults restored.');
  }
}

class AddServer extends StatefulWidget {
  const AddServer({super.key, required this.existing});
  final List<Server> existing;
  @override
  State<AddServer> createState() => _AddServerState();
}

class _AddServerState extends State<AddServer> {
  final form = GlobalKey<FormState>();
  final name = TextEditingController();
  final address = TextEditingController();
  Engine engine = Engine.samp;
  @override
  void dispose() {
    name.dispose();
    address.dispose();
    super.dispose();
  }

  Server? parse() {
    final pair = address.text.trim().toLowerCase().split(':');
    if (pair.length != 2) return null;
    final host = pair.first;
    final port = int.tryParse(pair.last);
    if (host.length > 253 ||
        !host
            .split('.')
            .every(
              (label) => RegExp(
                r'^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$',
              ).hasMatch(label),
            ) ||
        port == null ||
        port < 1 ||
        port > (engine == Engine.mta ? 65412 : 65535)) {
      return null;
    }
    return Server(name.text.trim(), host, port, engine);
  }

  @override
  Widget build(BuildContext context) => Form(
    key: form,
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const Text(
          'Add a server',
          style: TextStyle(fontSize: 24, fontWeight: FontWeight.w900),
        ),
        const SizedBox(height: 15),
        TextFormField(
          controller: name,
          maxLength: 60,
          decoration: const InputDecoration(labelText: 'Name', counterText: ''),
          validator: (value) =>
              value == null || value.trim().isEmpty ? 'Enter a name.' : null,
        ),
        const SizedBox(height: 10),
        TextFormField(
          controller: address,
          keyboardType: TextInputType.url,
          decoration: const InputDecoration(
            labelText: 'IP:Port',
            hintText: 'server.example.org:7777',
          ),
          validator: (_) {
            final server = parse();
            if (server == null) {
              return 'Enter an IPv4 address or hostname and a valid port.';
            }
            if (widget.existing.any((item) => item.id == server.id)) {
              return 'This server is already listed.';
            }
            return null;
          },
        ),
        const SizedBox(height: 10),
        DropdownButtonFormField<Engine>(
          initialValue: engine,
          decoration: const InputDecoration(labelText: 'Engine'),
          items: Engine.values
              .map((e) => DropdownMenuItem(value: e, child: Text(e.label)))
              .toList(),
          onChanged: (e) {
            if (e != null) setState(() => engine = e);
          },
        ),
        const SizedBox(height: 16),
        FilledButton(
          onPressed: () {
            if (form.currentState!.validate()) Navigator.pop(context, parse());
          },
          child: const Text('Add server'),
        ),
      ],
    ),
  );
}

class AuraMark extends CustomPainter {
  const AuraMark(this.color);
  final Color color;
  @override
  void paint(Canvas canvas, Size size) {
    canvas.save();
    canvas.scale(size.width / 40, size.height / 40);
    final paint = Paint()
      ..shader = LinearGradient(
        begin: Alignment.topLeft,
        end: Alignment.bottomRight,
        colors: [color, const Color(0xffd946ef)],
      ).createShader(const Rect.fromLTWH(0, 0, 40, 40));
    canvas.drawPath(
      Path()
        ..moveTo(20, 3)
        ..lineTo(38, 35)
        ..lineTo(30, 35)
        ..lineTo(20, 16)
        ..lineTo(10, 35)
        ..lineTo(2, 35)
        ..close(),
      paint,
    );
    canvas.drawPath(
      Path()
        ..moveTo(20, 23)
        ..lineTo(26, 35)
        ..lineTo(14, 35)
        ..close(),
      paint,
    );
    canvas.restore();
  }

  @override
  bool shouldRepaint(AuraMark oldDelegate) => oldDelegate.color != color;
}

class GameplaySpawnDialog extends StatefulWidget {
  const GameplaySpawnDialog({super.key});
  @override
  State<GameplaySpawnDialog> createState() => _GameplaySpawnDialogState();
}

class _GameplaySpawnDialogState extends State<GameplaySpawnDialog> {
  final fields = List.generate(4, (i) => TextEditingController(text: i == 3 ? '0' : ''));
  String? error;
  @override
  void dispose() {
    for (final field in fields) { field.dispose(); }
    super.dispose();
  }
  @override
  Widget build(BuildContext context) => AlertDialog(
    title: const Text('Gameplay spawn'),
    content: SingleChildScrollView(
      child: Column(mainAxisSize: MainAxisSize.min, children: [
        const Text('Enter a known walkable position in the selected map section.'),
        for (var i = 0; i < 4; i++)
          TextField(
            controller: fields[i],
            keyboardType: const TextInputType.numberWithOptions(decimal: true, signed: true),
            decoration: InputDecoration(labelText: ['X', 'Y', 'Z', 'Interior'][i]),
          ),
        if (error != null) Text(error!),
      ]),
    ),
    actions: [
      TextButton(onPressed: () => Navigator.pop(context), child: const Text('Cancel')),
      FilledButton(onPressed: () {
        final values = fields.map((f) => double.tryParse(f.text.trim())).toList();
        if (values.any((v) => v == null || !v.isFinite) ||
            values[3]! < 0 || values[3]! > 255 ||
            values[3] != values[3]!.truncateToDouble()) {
          setState(() => error = 'Enter finite coordinates and an integer interior from 0 to 255.');
          return;
        }
        Navigator.pop(context, values.cast<double>());
      }, child: const Text('Play')),
    ],
  );
}
