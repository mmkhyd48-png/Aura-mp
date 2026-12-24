// Run explicitly against the disposable official server from mta/README.md.
import 'dart:io';

import 'package:aura_mp/config.dart';
import 'package:aura_mp/mta_link.dart';
import 'package:aura_mp/mta_world_link.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  test('real MTA world with two authorized Dart clients', () async {
    final password = Platform.environment['AURA_TEST_PASSWORD']!;
    const server = Server('Local MTA', '127.0.0.1', 22403, Engine.mta);
    final first = MtaWorldLink(server, 22405, 'aura_test1', password);
    final second = MtaWorldLink(server, 22405, 'aura_test2', password);
    final denied = MtaWorldLink(server, 22405, 'aura_other', password);
    addTearDown(first.close);
    addTearDown(second.close);
    addTearDown(denied.close);
    await expectLater(denied.open(), throwsA(isA<MtaLinkError>()));
    final a = await first.open();
    final b = await second.open();
    expect(a.localId, isNot(b.localId));
    expect(b.actors.length, 2);
    expect(b.nativePlayers, 0);
    await Future<void>.delayed(const Duration(milliseconds: 150));
    final moved = await first.step(1, 0, chat: 'Dart client live');
    expect(moved.local.x, greaterThan(a.local.x));
    final seen = await second.step(0, 0);
    expect(seen.actors.firstWhere((p) => p.id == a.localId).x, moved.local.x);
    expect(seen.chat.single.text, 'Dart client live');
    await first.close();
    await Future<void>.delayed(const Duration(milliseconds: 150));
    expect((await second.step(0, 0)).actors.length, 1);
  });
}
