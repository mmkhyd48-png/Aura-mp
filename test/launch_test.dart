import 'package:aura_mp/config.dart';
import 'package:aura_mp/launch.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('MTA selection never enters the SA-MP platform channel', () async {
    const channel = MethodChannel('com.auramp.launcher/client');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    final calls = <MethodCall>[];
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call);
      return null;
    });
    addTearDown(() => messenger.setMockMethodCallHandler(channel, null));
    await expectLater(
      LaunchService().online(
        const Server('Test', '127.0.0.1', 22003, Engine.mta),
        'Aura_Test',
        '/synthetic',
      ),
      throwsUnsupportedError,
    );
    expect(calls, isEmpty);
  });

  test(
    'server selection sends native gameplay the imported folder and endpoint',
    () async {
      const channel = MethodChannel('com.auramp.launcher/client');
      final messenger =
          TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
      final calls = <MethodCall>[];
      messenger.setMockMethodCallHandler(channel, (call) async {
        calls.add(call);
        return call.method == 'gameDirectoryReady' ? true : null;
      });
      addTearDown(() => messenger.setMockMethodCallHandler(channel, null));

      final service = LaunchService();
      const directory = '/data/Aura MP/Game';
      expect(await service.hasGameDirectory(directory), isTrue);
      await service.online(
        const Server('Test', '127.0.0.1', 8777, Engine.samp),
        'Aura_Test',
        directory,
      );
      expect(calls.map((call) => call.method), [
        'gameDirectoryReady',
        'playServer',
      ]);
      expect(calls.first.arguments, directory);
      expect(calls.last.arguments, {
        'host': '127.0.0.1',
        'port': 8777,
        'nickname': 'Aura_Test',
        'gameDir': directory,
      });
    },
  );
  test('offline native world uses the imported directory and default spawn', () async {
    const channel = MethodChannel('com.auramp.launcher/client');
    final messenger = TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    final calls = <MethodCall>[];
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call);
      return null;
    });
    addTearDown(() => messenger.setMockMethodCallHandler(channel, null));
    await LaunchService().playImportedWorld('/data/Aura MP/Game');
    expect(calls.single.method, 'playGameDirectory');
    expect(calls.single.arguments, {
      'gameDir': '/data/Aura MP/Game',
      'x': 1910.64,
      'y': -1395.5,
      'z': 19.5457,
      'interior': 0,
    });
  });

}
