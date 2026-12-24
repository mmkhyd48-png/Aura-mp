import 'dart:async';
import 'dart:convert';

import 'package:aura_mp/config.dart';
import 'package:aura_mp/mta_world_connection.dart';
import 'package:aura_mp/mta_world_link.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:material_ui/material_ui.dart';

class _Link implements MtaWorldLink {
  final result = Completer<MtaWorldSnapshot>();
  int steps = 0;
  bool closed = false;

  @override
  Future<MtaWorldSnapshot> open() => result.future;

  @override
  Future<MtaWorldSnapshot> step(double dx, double dy, {String? chat}) async {
    steps++;
    return result.future;
  }

  @override
  Future<void> close() async {
    closed = true;
  }
}

MtaWorldSnapshot snapshot() => MtaWorldSnapshot.parse(
  utf8.encode(
    jsonEncode([
      {
        'api': 1,
        'id': 'id',
        'seq': 0,
        'port': 22003,
        'dimension': 65001,
        'localId': 1,
        'nativePlayers': 0,
        'cursor': 0,
        'actors': [
          {'id': 1, 'x': 1600, 'y': -2500, 'z': 13.55, 'yaw': 0, 'model': 7},
        ],
        'chat': [],
      },
    ]),
  ),
  'id',
  0,
  22003,
  0,
);

void main() {
  testWidgets('companion joins, polls, and clears session on background', (
    tester,
  ) async {
    final link = _Link();
    const server = Server('Local', '127.0.0.1', 22003, Engine.mta);
    await tester.pumpWidget(
      MaterialApp(
        home: MtaWorldConnection(
          server,
          createLink: (s, p, a, pass) {
            expect(s, server);
            expect(p, 22005);
            expect(a, 'aura_test');
            expect(pass, 'fixture');
            return link;
          },
        ),
      ),
    );
    final fields = find.byType(TextField);
    await tester.enterText(fields.at(1), 'aura_test');
    await tester.enterText(fields.at(2), 'fixture');
    await tester.ensureVisible(find.text('Join companion sandbox'));
    await tester.tap(find.text('Join companion sandbox'));
    await tester.pump();
    link.result.complete(snapshot());
    await tester.pump();
    expect(find.text('Companions: 1 · Native MTA players: 0'), findsOneWidget);
    await tester.pump(const Duration(milliseconds: 160));
    expect(link.steps, 1);
    tester.binding.handleAppLifecycleStateChanged(AppLifecycleState.paused);
    tester.binding.handleAppLifecycleStateChanged(AppLifecycleState.resumed);
    await tester.pump(const Duration(seconds: 1));
    expect(link.closed, isTrue);
    expect(link.steps, 1);
    expect(find.text('Join companion sandbox'), findsOneWidget);
  });
}
