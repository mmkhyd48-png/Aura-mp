import 'package:aura_mp/config.dart';
import 'package:aura_mp/launch.dart';
import 'package:aura_mp/main.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:shared_preferences/shared_preferences.dart';

// Keep the dashboard's status polling on loopback for widget tests.
class _TestConfig extends ConfigService {
  _TestConfig(super.preferences);

  @override
  List<Server> get servers => const [
    Server('Restricted', '127.0.0.1', 7777, Engine.samp, requiresVac: true),
    Server('Ordinary', '127.0.0.1', 7778, Engine.samp),
  ];
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  const channel = MethodChannel('com.auramp.launcher/client');
  final messenger =
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;

  setUp(() => SharedPreferences.setMockInitialValues({}));
  tearDown(() => messenger.setMockMethodCallHandler(channel, null));

  test(
    'VAC survives saved entries and recognizes Valrise host aliases',
    () async {
      final config = ConfigService(await SharedPreferences.getInstance());
      final old = {
        'name': 'Existing',
        'host': 'play.valrise-rp.com',
        'port': 7777,
        'engine': 'samp',
      };
      await config.set('servers', [old]);
      config.load();
      final featured = config.servers.singleWhere(
        (s) => s.address == 'play.valrise-rp.com:7777',
      );
      expect(featured.name, 'Valrise RP');
      expect(featured.requiresVac, isTrue);
      for (final host in ['new.VALRISE-RP.com', 'test-Valrise.example']) {
        final server = Server.fromJson({
          ...old,
          'host': host,
          'requiresVac': false,
        });
        expect(server.requiresVac, isTrue);
      }
      const ordinary = Server(
        'Valrise RP',
        'example.invalid',
        7777,
        Engine.samp,
      );
      expect(Server.fromJson(ordinary.toJson()).requiresVac, isFalse);
      const flagged = Server(
        'Test',
        'example.invalid',
        7777,
        Engine.samp,
        requiresVac: true,
      );
      expect(Server.fromJson(flagged.toJson()).requiresVac, isTrue);
      expect(flagged.id, ordinary.id);
    },
  );

  test('VAC cannot fall through to playServer even on direct launch', () async {
    final calls = <String>[];
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call.method);
      return true;
    });
    final service = LaunchService();
    for (final invalid in ['', 'malformed', 'https://example.invalid']) {
      expect(await service.hasValriseClient(invalid), isFalse);
    }
    await expectLater(
      service.online(valriseRp, 'Test', '/synthetic'),
      throwsUnsupportedError,
    );
    expect(calls, isEmpty);
  });

  test(
    'an unavailable Android package check reports an unknown result',
    () async {
      final service = LaunchService();
      expect(await service.hasValriseClient('org.example.fixture'), isNull);
      messenger.setMockMethodCallHandler(channel, (call) async {
        throw PlatformException(code: 'unavailable');
      });
      expect(await service.hasValriseClient('org.example.fixture'), isNull);
    },
  );

  testWidgets(
    'Android checks only the configured app and stays in the launcher',
    (tester) async {
      tester.view.physicalSize = const Size(390, 900);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      final prefs = await SharedPreferences.getInstance();
      final config = _TestConfig(prefs);
      final calls = <MethodCall>[];
      var installed = false;
      messenger.setMockMethodCallHandler(channel, (call) async {
        calls.add(call);
        return installed;
      });
      await tester.pumpWidget(AuraApp(config: config));
      await tester.pumpAndSettle();
      expect(find.text('VAC'), findsNWidgets(2));

      Future<void> tap(String label) async {
        final button = find.text(label);
        await tester.ensureVisible(button);
        await tester.tap(button);
        await tester.pumpAndSettle();
      }

      await tap('PLAY ONLINE');
      expect(find.textContaining('official VAC-enabled'), findsOneWidget);
      expect(calls, isEmpty);
      await tap('Settings');
      final field = find.widgetWithText(
        TextFormField,
        'Official VAC Client Package ID',
      );
      await tester.ensureVisible(field);
      expect(tester.widget<TextFormField>(field).controller!.text, isEmpty);
      await tester.enterText(field, ' org.example.fixture ');
      await tester.pumpAndSettle();
      expect(
        (ConfigService(prefs)..load()).string('vacPackage'),
        'org.example.fixture',
      );
      await tap('Home');
      await tap('PLAY ONLINE');
      expect(calls.single.method, 'hasValriseClient');
      expect(calls.single.arguments, 'org.example.fixture');
      expect(find.textContaining('official VAC-enabled'), findsOneWidget);
      installed = true;
      await tap('PLAY ONLINE');
      expect(find.textContaining('Configured app detected'), findsOneWidget);
      await tap('Servers');
      expect(find.text('Ordinary'), findsOneWidget);
      expect(find.text('VAC'), findsOneWidget);
      await tap('Restricted');
      expect(find.text('VAC'), findsNWidgets(2));
      await tap('CONNECT');
      expect(calls.map((c) => c.method), [
        'hasValriseClient',
        'hasValriseClient',
        'hasValriseClient',
      ]);
      expect(config.string('last'), isEmpty);
      expect(config.strings('recent'), isEmpty);
      await tester.pumpWidget(const SizedBox.shrink());
      await tester.pump(const Duration(seconds: 5));
    },
  );

  testWidgets('iOS shows the requirement without an Android package lookup', (
    tester,
  ) async {
    final config = _TestConfig(await SharedPreferences.getInstance());
    await config.set('vacPackage', 'org.example.fixture');
    final calls = <String>[];
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call.method);
      return true;
    });
    await tester.pumpWidget(AuraApp(config: config));
    await tester.pumpAndSettle();
    final button = find.text('PLAY ONLINE');
    await tester.ensureVisible(button);
    await tester.tap(button);
    await tester.pumpAndSettle();
    expect(find.textContaining('official VAC-enabled'), findsOneWidget);
    expect(calls, isEmpty);
    await tester.pumpWidget(const SizedBox.shrink());
    await tester.pump(const Duration(seconds: 5));
  }, variant: TargetPlatformVariant.only(TargetPlatform.iOS));
}
