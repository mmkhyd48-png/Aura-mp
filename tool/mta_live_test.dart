// Run explicitly against a private MTA instance. See mta/README.md.
import 'dart:io';

import 'package:aura_mp/config.dart';
import 'package:aura_mp/mta_link.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  test('MTA authenticates and maintains isolated Aura connections', () async {
    final cert = Platform.environment['AURA_TEST_TLS_CERT'];
    if (cert != null) {
      SecurityContext.defaultContext.setTrustedCertificates(cert);
    }
    final password = Platform.environment['AURA_TEST_PASSWORD'];
    if (password == null || password.isEmpty) {
      fail('Set AURA_TEST_PASSWORD for the disposable loopback accounts.');
    }
    MtaLink link(String name, {int port = 22403}) {
      final server = Server(
        'Local',
        cert == null ? '127.0.0.1' : 'localhost',
        port,
        Engine.mta,
      );
      final link = MtaLink(
        server,
        cert == null ? 22405 : 22443,
        name,
        password,
      );
      addTearDown(link.close);
      return link;
    }

    final denied = throwsA(
      isA<MtaLinkError>().having(
        (e) => e.message,
        'reason',
        contains('Access denied'),
      ),
    );
    await expectLater(link('aura_other').refresh(), denied);
    final conflict = throwsA(
      isA<MtaLinkError>().having(
        (e) => e.message,
        'reason',
        contains('game port'),
      ),
    );
    await expectLater(link('aura_test1', port: 22404).refresh(), conflict);
    final first = link('aura_test1');
    final opened = await first.refresh();
    expect(opened.name, 'Aura Loopback');
    expect(opened.version, startsWith('1.6.'));
    expect(opened.links, 1);
    expect(opened.players, 0);
    await expectLater(link('aura_test1').refresh(), conflict);
    final second = link('aura_test2');
    expect((await second.refresh()).links, 2);
    expect((await first.refresh()).links, 2);
    await second.close();
    expect((await first.refresh()).links, 1);
    // Leave the first session without a heartbeat to simulate a dropped client.
    await Future<void>.delayed(const Duration(seconds: 17));
    final replacement = link('aura_test1');
    expect((await replacement.refresh()).links, 1);
    await expectLater(first.refresh(), conflict);
    await first.close();
    expect((await replacement.refresh()).links, 1);
    await replacement.close();
    expect((await link('aura_test1').refresh()).links, 1);
  });
}
