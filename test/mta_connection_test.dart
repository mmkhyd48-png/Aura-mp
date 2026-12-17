import 'dart:async';
import 'dart:convert';

import 'package:aura_mp/config.dart';
import 'package:aura_mp/mta_connection.dart';
import 'package:aura_mp/mta_link.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:material_ui/material_ui.dart';

class _Link implements MtaLink {
  final ready = Completer<MtaSnapshot>();
  int updates = 0;
  bool closed = false;

  @override
  Future<MtaSnapshot> refresh() {
    updates++;
    return ready.future;
  }

  @override
  Future<void> close() async => closed = true;
}

void main() {
  testWidgets(
    'MTA resource session handles denial, retry, pause and late replies',
    (tester) async {
      const server = Server('Test', 'example.invalid', 22003, Engine.mta);
      final links = <_Link>[];
      await tester.pumpWidget(
        MaterialApp(
          home: Scaffold(
            body: SingleChildScrollView(
              child: MtaConnection(
                server,
                createLink: (target, port, account, password) {
                  expect(target, server);
                  expect(port, 443);
                  expect(account, 'aura_test');
                  expect(password, 'fixture');
                  links.add(_Link());
                  return links.last;
                },
              ),
            ),
          ),
        ),
      );
      final fields = find.byType(TextField);
      await tester.enterText(fields.at(1), 'aura_test');
      Future<_Link> connect() async {
        expect(tester.widget<TextField>(fields.last).controller!.text, isEmpty);
        await tester.enterText(fields.last, 'fixture');
        await tester.tap(find.text('Connect to resource'));
        await tester.pump();
        return links.last;
      }

      final denied = await connect();
      denied.ready.completeError(const MtaLinkError('Denied'));
      await tester.pump();
      expect(find.text('Denied'), findsOneWidget);
      expect(denied.closed, isTrue);
      final data = MtaSnapshot.parse(
        utf8.encode(
          jsonEncode([
            {
              'id': 'id',
              'seq': 0,
              'port': 22003,
              'name': 'Live',
              'version': '1.6',
              'map': 'Lab',
              'mode': 'Test',
              'players': 0,
              'capacity': 8,
              'links': 1,
              'hour': 2,
              'minute': 5,
              'weather': 0,
            },
          ]),
        ),
        'id',
        0,
        22003,
      );
      final active = await connect();
      active.ready.complete(data);
      await tester.pump();
      expect(find.text('Connected to Live'), findsOneWidget);
      await tester.pump(const Duration(seconds: 4));
      expect(active.updates, 2);
      tester.binding.handleAppLifecycleStateChanged(AppLifecycleState.paused);
      tester.binding.handleAppLifecycleStateChanged(AppLifecycleState.resumed);
      await tester.pump(const Duration(seconds: 5));
      expect(active.closed, isTrue);
      expect(active.updates, 2);
      final late = await connect();
      await tester.tap(find.text('Cancel'));
      late.ready.complete(data);
      await tester.pump();
      expect(late.closed, isTrue);
      expect(find.text('Connected to Live'), findsNothing);
      expect(find.text('Connect to resource'), findsOneWidget);
    },
  );
}
