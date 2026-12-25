import 'dart:convert';

import 'package:aura_mp/mta_companion_native_view.dart';
import 'package:aura_mp/mta_world_link.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

MtaWorldSnapshot snapshot(int seq) => MtaWorldSnapshot.parse(
  utf8.encode(
    jsonEncode([
      {
        'api': 1,
        'id': 'id',
        'seq': seq,
        'port': 22003,
        'dimension': 65001,
        'localId': 1,
        'nativePlayers': 0,
        'cursor': 0,
        'actors': [
          {'id': 1, 'x': 1600, 'y': -2500, 'z': 13.55, 'yaw': 0, 'model': 7},
          {'id': 2, 'x': 1603, 'y': -2500, 'z': 13.55, 'yaw': 90, 'model': 7},
        ],
        'chat': [],
      },
    ]),
  ),
  'id',
  seq,
  22003,
  0,
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  const channel = MethodChannel('test/aura_companion');
  final messenger =
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
  tearDown(() => messenger.setMockMethodCallHandler(channel, null));

  test(
    'rebase new renderer, retry not-ready, advance roster, sample same sequence',
    () async {
      final calls = <MethodCall>[];
      messenger.setMockMethodCallHandler(channel, (call) async {
        calls.add(call);
        if (calls.length == 1) return {'ready': false};
        return {
          'ready': true,
          'direction': [0.6, 0.8],
        };
      });
      final controller = MtaCompanionViewController(42, channel: channel);
      expect(await controller.exchange(snapshot(8)), isNull);
      expect(await controller.exchange(snapshot(9)), (x: 0.6, y: 0.8));
      expect(await controller.exchange(snapshot(11)), (x: 0.6, y: 0.8));
      expect(await controller.exchange(snapshot(11)), (x: 0.6, y: 0.8));
      await expectLater(
        controller.exchange(snapshot(10)),
        throwsFormatException,
      );
      expect(calls.map((c) => c.method), everyElement('exchange'));
      expect((calls[0].arguments as Map)['sequence'], 0);
      expect((calls[1].arguments as Map)['sequence'], 0);
      expect((calls[2].arguments as Map)['sequence'], 2);
      expect(calls[3].arguments, isNull);
      final payload = calls[1].arguments as Map;
      expect(payload.keys.toSet(), {'sequence', 'localId', 'actors'});
      expect(payload['actors'], [
        1.0,
        1600.0,
        -2500.0,
        13.55,
        0.0,
        7.0,
        2.0,
        1603.0,
        -2500.0,
        13.55,
        90.0,
        7.0,
      ]);
      // The UI bridge includes no web credential, original session ID or server endpoint.
    },
  );

  test('busy native exchange keeps last accepted sequence and stays usable', () async {
    final calls = <MethodCall>[];
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call);
      if (calls.length == 2 || calls.length == 3) return {'ready': false};
      return {'ready': true, 'direction': [0.0, 1.0]};
    });
    final controller = MtaCompanionViewController(42, channel: channel);
    expect(await controller.exchange(snapshot(10)), (x: 0.0, y: 1.0));
    expect(await controller.exchange(snapshot(11)), isNull);
    expect(await controller.exchange(snapshot(12)), isNull);
    expect(await controller.exchange(snapshot(13)), (x: 0.0, y: 1.0));
    expect(await controller.exchange(snapshot(13)), (x: 0.0, y: 1.0));
    expect(calls.take(4).map((c) => (c.arguments as Map)['sequence']), [0, 1, 2, 3]);
    expect(calls.last.arguments, isNull);
  });

  test('rejects malformed native input and concurrent exchanges', () async {
    messenger.setMockMethodCallHandler(
      channel,
      (_) async => {
        'ready': true,
        'direction': [1.0, 1.0],
      },
    );
    final controller = MtaCompanionViewController(42, channel: channel);
    final pending = controller.exchange(snapshot(0));
    final pendingCheck = expectLater(pending, throwsFormatException);
    await expectLater(controller.exchange(snapshot(1)), throwsStateError);
    await pendingCheck;
    messenger.setMockMethodCallHandler(
      channel,
      (_) async => {
        'ready': true,
        'direction': [0.0, 0.0],
      },
    );
    expect(await controller.exchange(snapshot(1)), (x: 0.0, y: 0.0));
  });
}
