import 'dart:io';

import 'package:archive/archive.dart';
import 'package:aura_mp/files.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  const paths = MethodChannel('plugins.flutter.io/path_provider');
  final messenger =
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
  late Directory workspace;
  late DownloadService service;

  setUp(() async {
    workspace = await Directory.systemTemp.createTemp('aura-test-');
    messenger.setMockMethodCallHandler(paths, (call) async => workspace.path);
    service = DownloadService();
    await service.initialize();
  });

  tearDown(() async {
    service.dispose();
    messenger.setMockMethodCallHandler(paths, null);
    await workspace.delete(recursive: true);
  });

  Future<String> createZip(String name, List<ArchiveFile> entries) async {
    final archive = Archive();
    for (final entry in entries) {
      archive.add(entry);
    }
    final file = File('${workspace.path}/$name.zip');
    await file.writeAsBytes(ZipEncoder().encode(archive));
    return file.path;
  }

  test('ZIP import extracts files, rescans, and moves disabled mods', () async {
    final path = await createZip('game', [
      ...DownloadService.requiredFolders.map(
        (name) => ArchiveFile.directory('$name/'),
      ),
      ArchiveFile.string('modloader/Practice/README.txt', 'Practice maps'),
    ]);
    await service.install(path: path);

    expect(service.found, containsAll(DownloadService.requiredFolders));
    expect(service.mods, {'Practice': true});
    await service.toggle('Practice', false);
    expect(service.mods, {'Practice': false});
    expect(
      await File(
        '${service.game.parent.path}/Disabled Mods/Practice/README.txt',
      ).readAsString(),
      'Practice maps',
    );
    await service.toggle('Practice', true);
    expect(service.mods, {'Practice': true});
  });

  test(
    'bundled package installs offline and records its verified version',
    () async {
      expect(await service.loadManifest(''), isTrue);
      final guide = service.packages.single;
      await service.install(package: guide);
      expect(service.installed[guide.id], guide.version);
      final file = File('${service.game.path}/Aura MP Guide.txt');
      expect(await file.readAsString(), contains('Aura MP 1.0.0'));
    },
  );

  test(
    'split game archives merge and an invalid part stops the queue',
    () async {
      final first = await createZip('part1', [
        ArchiveFile.string('models/world.img', 'first'),
      ]);
      final second = await createZip('part2', [
        ArchiveFile.string('data/maps.ipl', 'second'),
      ]);
      await service.installLocalArchives([first, second]);
      expect(
        await File('${service.game.path}/models/world.img').readAsString(),
        'first',
      );
      expect(
        await File('${service.game.path}/data/maps.ipl').readAsString(),
        'second',
      );

      final bad = await createZip('invalid', [
        ArchiveFile.string('../escape.txt', 'invalid'),
      ]);
      final third = await createZip('part3', [
        ArchiveFile.string('models/unused.img', 'must not run'),
      ]);
      await expectLater(
        service.installLocalArchives([first, bad, third]),
        throwsFormatException,
      );
      expect(
        await File('${service.game.path}/models/world.img').readAsString(),
        'first',
      );
      expect(
        await File('${service.game.path}/models/unused.img').exists(),
        isFalse,
      );
      expect(service.job, isNull);
    },
  );

  test('flat imported maps are recognized without original folder names', () async {
    final path = await createZip('flat', [
      ArchiveFile.string('section.ide', 'definition'),
      ArchiveFile.string('section.ipl', 'placement'),
      ArchiveFile.string('world_1.img', 'archive'),
      ArchiveFile.string('section.col', 'collision'),
    ]);
    await service.install(path: path);
    expect(service.hasFlatNativeMap, isTrue);
    expect(service.found.length, lessThan(DownloadService.requiredFolders.length));
  });

  test('unsafe archive paths never reach the game directory', () async {
    final path = await createZip('unsafe', [
      ArchiveFile.string(
        'data/safe.txt',
        'Do not commit after an invalid entry',
      ),
      ArchiveFile.string('../unsafe.txt', 'Outside destination'),
    ]);
    await expectLater(service.install(path: path), throwsFormatException);

    expect(await File('${service.game.path}/data/safe.txt').exists(), isFalse);
    expect(
      await File('${service.game.parent.path}/unsafe.txt').exists(),
      isFalse,
    );
    expect(service.job, isNull);
  });

  test('corrupt archives fail without installing partial files', () async {
    final path = '${workspace.path}/corrupt.zip';
    await File(path).writeAsString('this is not a zip archive');

    await expectLater(service.install(path: path), throwsA(isA<FormatException>()));
    expect(await File('${service.game.path}/data/corrupt.txt').exists(), isFalse);
    expect(service.job, isNull);
  });

  test('extraction failure rolls back staged files and preserves the game tree', () async {
    final path = await createZip('rollback', [
      ArchiveFile.string('data/new.txt', 'temporary'),
      ArchiveFile.string('data', 'conflicting file'),
    ]);

    await expectLater(service.install(path: path), throwsA(isA<FormatException>()));
    expect(await File('${service.game.path}/data/new.txt').exists(), isFalse);
    expect(await File('${service.game.path}/data').exists(), isFalse);
    expect(service.job, isNull);
  });
}
