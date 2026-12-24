import 'dart:convert';
import 'dart:io';

import 'package:aura_mp/config.dart';
import 'package:aura_mp/mta_link.dart';
import 'package:aura_mp/mta_world_link.dart';
import 'package:flutter_test/flutter_test.dart';

const local = Server('Test', '127.0.0.1', 22003, Engine.mta);

Map<String, Object> reply(
  Map body, {
  Object? actors,
  Object? chat,
  int cursor = 0,
}) => {
  'api': 1,
  'id': body['id'],
  'seq': body['seq'],
  'port': body['port'],
  'dimension': 65001,
  'localId': 1,
  'nativePlayers': 0,
  'cursor': cursor,
  'actors':
      actors ??
      [
        {'id': 1, 'x': 1600, 'y': -2500, 'z': 13.55, 'yaw': 0, 'model': 7},
      ],
  'chat': chat ?? [],
};

void main() {
  test('strict snapshot bounds and unique actor identities', () {
    const body = {'id': 'test', 'seq': 1, 'port': 22003};
    final valid = reply(body);
    MtaWorldSnapshot parse(Map data) => MtaWorldSnapshot.parse(
      utf8.encode(jsonEncode([data])),
      'test',
      1,
      22003,
      0,
    );
    expect(parse(valid).local.x, 1600);
    final actor = (valid['actors'] as List).first;
    for (final invalid in [
      {...valid, 'dimension': 0},
      {...valid, 'seq': 2},
      {
        ...valid,
        'actors': [actor, actor],
      },
      {
        ...valid,
        'actors': [
          {...actor as Map, 'x': 999999},
        ],
      },
      {
        ...valid,
        'cursor': 1,
        'chat': [
          {'id': 1, 'actor': 2, 'text': 'a\n'},
        ],
      },
      {
        ...valid,
        'cursor': 1,
        'chat': [
          {'id': 1, 'actor': 2, 'text': 'first'},
          {'id': 1, 'actor': 2, 'text': 'duplicate'},
        ],
      },
    ]) {
      expect(() => parse(invalid), throwsFormatException);
    }
  });

  test('rejects non-MTA, VAC, invalid endpoints and accounts', () {
    for (final target in [
      const Server('Bad', 'a@b', 22003, Engine.mta),
      const Server('Bad', '127.0.0.1', 22003, Engine.samp),
      const Server('Bad', '127.0.0.1', 22003, Engine.mta, requiresVac: true),
    ]) {
      expect(
        () => MtaWorldLink(target, 443, 'aura_test', 'secret'),
        throwsA(isA<MtaLinkError>()),
      );
    }
    expect(
      () => MtaWorldLink(local, 443, 'admin', 'secret'),
      throwsA(isA<MtaLinkError>()),
    );
  });

  test(
    'open, movement, transient rate limit, close and no concurrent requests',
    () async {
      final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
      addTearDown(() => server.close(force: true));
      final paths = <String>[];
      String? id;
      server.listen((request) async {
        expect(
          request.headers.value(HttpHeaders.authorizationHeader),
          'Basic ${base64Encode(utf8.encode('aura_test:fixture'))}',
        );
        final data = jsonDecode(await utf8.decoder.bind(request).join()) as Map;
        id ??= data['id'] as String;
        expect(data['id'], id);
        expect(data['seq'], paths.length);
        paths.add(request.uri.path);
        if (paths.length == 2) {
          expect(data['dx'], 1);
          request.response.statusCode = 429;
        } else if (request.uri.path.endsWith('/close')) {
          request.response.statusCode = 204;
        } else {
          request.response.write(jsonEncode([reply(data)]));
        }
        await request.response.close();
      });
      final link = MtaWorldLink(local, server.port, 'aura_test', 'fixture');
      addTearDown(link.close);
      expect((await link.open()).localId, 1);
      final first = link.step(1, 0);
      expect(() => link.step(0, 1), throwsA(isA<MtaLinkError>()));
      await expectLater(first, throwsA(isA<MtaWorldRateLimited>()));
      expect((await link.step(0, 1)).actors.length, 1);
      await link.close();
      await link.close();
      expect(paths, [
        '/aura_world/v1/open',
        '/aura_world/v1/step',
        '/aura_world/v1/step',
        '/aura_world/v1/close',
      ]);
    },
  );

  test(
    'rejects redirect and closes an ambiguous open without following it',
    () async {
      final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
      addTearDown(() => server.close(force: true));
      final paths = <String>[];
      server.listen((request) async {
        paths.add(request.uri.path);
        await request.drain<void>();
        if (request.uri.path.endsWith('/open')) {
          request.response.statusCode = 307;
          request.response.headers.set(HttpHeaders.locationHeader, '/other');
        } else {
          request.response.statusCode = 204;
        }
        await request.response.close();
      });
      final link = MtaWorldLink(local, server.port, 'aura_test', 'fixture');
      await expectLater(link.open(), throwsA(isA<MtaLinkError>()));
      await link.close();
      expect(paths, ['/aura_world/v1/open', '/aura_world/v1/close']);
    },
  );
}
