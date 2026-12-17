import 'dart:convert';
import 'dart:io';

import 'package:aura_mp/config.dart';
import 'package:aura_mp/mta_link.dart';
import 'package:flutter_test/flutter_test.dart';

const local = Server('Test', '127.0.0.1', 22003, Engine.mta);

void main() {
  test('rejects other protocols, invalid hosts and non-resource accounts', () {
    for (final server in [
      const Server('Other', '127.0.0.1', 22003, Engine.samp),
      const Server('Bad', 'host/user', 22003, Engine.mta),
      const Server('Bad', 'name@host', 22003, Engine.mta),
    ]) {
      expect(
        () => MtaLink(server, 443, 'aura_test', 'fixture'),
        throwsA(isA<MtaLinkError>()),
      );
    }
    expect(
      () => MtaLink(local, 443, 'Admin', 'fixture'),
      throwsA(isA<MtaLinkError>()),
    );
    expect(
      () => MtaLink(local, 65536, 'aura_test', 'fixture'),
      throwsA(isA<MtaLinkError>()),
    );
  });

  test(
    'coalesces refreshes and closes an in-flight session exactly once',
    () async {
      final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
      addTearDown(() => server.close(force: true));
      final paths = <String>[];
      final ids = <String>{};
      server.listen((request) async {
        paths.add(request.uri.path);
        expect(request.method, 'POST');
        expect(
          request.headers.value(HttpHeaders.authorizationHeader),
          'Basic ${base64Encode(utf8.encode('aura_test:fixture'))}',
        );
        final body = jsonDecode(await utf8.decoder.bind(request).join());
        ids.add(body['id'] as String);
        expect(body['seq'], paths.length - 1);
        expect(body['port'], 22003);
        if (request.uri.path.endsWith('/close')) {
          request.response.statusCode = 204;
        } else {
          request.response.write(
            jsonEncode([
              {
                ...body as Map,
                'name': 'Local',
                'mode': 'Test',
                'map': 'Lab',
                'version': '1.6',
                'players': 0,
                'capacity': 8,
                'links': 1,
                'hour': 2,
                'minute': 3,
                'weather': 0,
              },
            ]),
          );
        }
        await request.response.close();
      });
      final link = MtaLink(local, server.port, 'aura_test', 'fixture');
      addTearDown(link.close);
      final opening = link.refresh();
      expect(link.refresh(), same(opening));
      expect((await opening).clock, '02:03');
      final pulse = link.refresh();
      await link.close();
      expect((await pulse).links, 1);
      await link.close();
      expect(link.refresh, throwsA(isA<MtaLinkError>()));
      expect(ids.single, hasLength(32));
      expect(paths, [
        '/aura_link/v1/open',
        '/aura_link/v1/pulse',
        '/aura_link/v1/close',
      ]);
    },
  );

  test(
    'does not follow redirects or accept oversized or mismatched replies',
    () async {
      final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
      addTearDown(() => server.close(force: true));
      var calls = 0;
      server.listen((request) async {
        final response = request.response;
        final body = jsonDecode(await utf8.decoder.bind(request).join()) as Map;
        expect(request.uri.path, '/aura_link/v1/open');
        switch (calls++) {
          case 0:
            response.statusCode = 307;
            response.headers.set(HttpHeaders.locationHeader, '/other');
          case 1:
            response.write('x' * 8193);
          default:
            response.write(
              jsonEncode([
                {
                  ...body,
                  'seq': 1,
                  'name': 'Local',
                  'mode': '',
                  'map': '',
                  'version': '1.6',
                  'players': 1,
                  'capacity': 2,
                  'links': 1,
                  'hour': 1,
                  'minute': 2,
                  'weather': 3,
                },
              ]),
            );
        }
        await response.close();
      });
      for (var i = 0; i < 3; i++) {
        final link = MtaLink(local, server.port, 'aura_test', 'fixture');
        await expectLater(link.refresh(), throwsA(isA<MtaLinkError>()));
        await link.close();
      }
      expect(calls, 3);
    },
  );
}
