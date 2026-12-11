import 'dart:convert';
import 'dart:io';

import 'package:aura_mp/config.dart';
import 'package:aura_mp/query.dart';
import 'package:flutter_test/flutter_test.dart';

List<int> sampString(String text, int width) {
  final bytes = utf8.encode(text);
  return [
    for (var i = 0; i < width; i++) (bytes.length >> (i * 8)) & 255,
    ...bytes,
  ];
}

List<int> aseString(String text) {
  final bytes = utf8.encode(text);
  return [bytes.length + 1, ...bytes];
}

void main() {
  test(
    'SA-MP queries info and rules with the server IP and little-endian port',
    () async {
      final host = await RawDatagramSocket.bind(
        InternetAddress.loopbackIPv4,
        0,
      );
      addTearDown(host.close);
      final port = host.port;
      final expectedHeader = [
        83,
        65,
        77,
        80,
        127,
        0,
        0,
        1,
        port & 255,
        port >> 8,
      ];
      final requests = <List<int>>[];
      final subscription = host.listen((event) {
        final request = host.receive();
        if (request == null) return;
        requests.add(request.data);
        final response = request.data.last == 105
            ? [
                1,
                115,
                0,
                132,
                1,
                ...sampString('Aura server', 4),
                ...sampString('Stunt', 4),
                ...sampString('English', 4),
              ]
            : [1, 0, ...sampString('lagcomp', 1), ...sampString('On', 1)];
        host.send(
          [...request.data, ...response],
          request.address,
          request.port,
        );
      });
      addTearDown(subscription.cancel);

      final result = await ServerQueryService().query(
        Server('Local', '127.0.0.1', port, Engine.samp),
        includeRules: true,
      );
      expect(requests, [
        [...expectedHeader, 105],
        [...expectedHeader, 114],
      ]);
      expect(result?.name, 'Aura server');
      expect(result?.players, 115);
      expect(result?.capacity, 388);
      expect(result?.mode, 'Stunt');
      expect(result?.language, 'English');
      expect(result?.password, isTrue);
      expect(result?.rules, {'lagcomp': 'On'});
      expect(result?.ping, isNonNegative);
    },
  );

  test(
    'MTA queries ASE on the offset port and parses the binary password flag',
    () async {
      final host = await RawDatagramSocket.bind(
        InternetAddress.loopbackIPv4,
        0,
      );
      addTearDown(host.close);
      final gamePort = host.port - 123;
      final requests = <List<int>>[];
      final subscription = host.listen((event) {
        final request = host.receive();
        if (request == null) return;
        requests.add(request.data);
        host.send(
          [
            ...ascii.encode('EYE1'),
            ...aseString('mta'),
            ...aseString('$gamePort'),
            ...aseString('Aura MTA'),
            ...aseString('Race'),
            ...aseString('San Andreas'),
            ...aseString('1.6'),
            2,
            1,
            ...aseString('12'),
            ...aseString('32'),
            ...aseString('language'),
            ...aseString('Spanish'),
            1,
          ],
          request.address,
          request.port,
        );
      });
      addTearDown(subscription.cancel);

      final result = await ServerQueryService().query(
        Server('Local', '127.0.0.1', gamePort, Engine.mta),
      );
      expect(requests, [
        [115],
      ]);
      expect(result?.name, 'Aura MTA');
      expect(result?.players, 12);
      expect(result?.capacity, 32);
      expect(result?.language, 'Spanish');
      expect(result?.password, isTrue);
      expect(result?.rules['Map'], 'San Andreas');
    },
  );
}
