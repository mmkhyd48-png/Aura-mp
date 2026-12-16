import 'dart:async';
import 'dart:io';

import 'package:archive/archive.dart';
import 'package:aura_mp/files.dart';
import 'package:dio/dio.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

class FixtureAdapter implements HttpClientAdapter {
  FixtureAdapter(this.responses);
  final List<ResponseBody Function(RequestOptions)> responses;
  final requests = <RequestOptions>[];
  var closed = false;

  @override
  Future<ResponseBody> fetch(RequestOptions options, Stream<Uint8List>? body,
      Future<void>? cancelFuture) async {
    requests.add(options);
    if (responses.isEmpty) throw StateError('No fixture response available');
    return responses.removeAt(0)(options);
  }

  @override
  void close({bool force = false}) => closed = true;
}

Future<List<int>> fixtureZip() async => ZipEncoder().encode(
      Archive()..add(ArchiveFile.string('data/fixture.txt', 'synthetic')),
    );

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  const paths = MethodChannel('plugins.flutter.io/path_provider');
  final messenger =
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
  late Directory workspace;
  Directory? workspace2;

  setUp(() async {
    workspace = await Directory.systemTemp.createTemp('aura-transfer-');
    messenger.setMockMethodCallHandler(paths, (call) async => workspace.path);
  });
  tearDown(() async {
    messenger.setMockMethodCallHandler(paths, null);
    await workspace.delete(recursive: true);
    if (workspace2 != null && await workspace2!.exists()) {
      await workspace2!.delete(recursive: true);
    }
  });

  DownloadService service(FixtureAdapter adapter) {
    final dio = Dio()..httpClientAdapter = adapter;
    return DownloadService(dio: dio);
  }

  Package package(String id) => Package(
        id, 'Fixture', '1', 0.001, 'https://fixture/$id.zip', '', '', 'test');

  test('resumes a partial download and validates Content-Range', () async {
    final bytes = await fixtureZip();
    final adapter = FixtureAdapter([
      (request) {
        final start = int.parse(request.headers['Range']!.toString().split('=').last.replaceAll('-', ''));
        return ResponseBody.fromBytes(bytes.sublist(start), 206, headers: {
          'content-range': ['bytes $start-${bytes.length - 1}/${bytes.length}'],
          'content-length': ['${bytes.length - start}'],
        });
      },
    ]);
    final serviceUnderTest = service(adapter);
    await serviceUnderTest.initialize();
    final item = package('resume');
    final partial = File('${serviceUnderTest.game.parent.path}/.downloads/${item.id}.zip.part')
      ..createSync(recursive: true);
    partial.writeAsBytesSync(bytes.sublist(0, bytes.length ~/ 2));
    await serviceUnderTest.install(package: item);
    expect(await File('${serviceUnderTest.game.path}/data/fixture.txt').readAsString(), 'synthetic');
    serviceUnderTest.dispose();
  });

  test('rejects invalid ranges and restarts when Range is ignored', () async {
    final bytes = await fixtureZip();
    final invalid = FixtureAdapter([(request) => ResponseBody.fromBytes(bytes, 206,
        headers: {'content-range': ['bytes 0-${bytes.length - 1}/${bytes.length}']}),
      (request) => ResponseBody.fromBytes(bytes, 206,
        headers: {'content-range': ['bytes 0-${bytes.length - 1}/${bytes.length}']})]);
    final invalidService = service(invalid);
    await invalidService.initialize();
    final invalidItem = package('invalid');
    final invalidPart = File('${invalidService.game.parent.path}/.downloads/${invalidItem.id}.zip.part')
      ..createSync(recursive: true);
    final prefix = bytes.sublist(0, bytes.length ~/ 2);
    invalidPart.writeAsBytesSync(prefix);
    await expectLater(invalidService.install(package: invalidItem), throwsA(isA<FormatException>()));
    expect(invalidPart.readAsBytesSync(), prefix);
    invalidService.dispose();

    final ignored = FixtureAdapter([(request) => ResponseBody.fromBytes(bytes, 200,
        headers: {'content-length': ['${bytes.length}']}),
      (request) => ResponseBody.fromBytes(bytes, 200,
        headers: {'content-length': ['${bytes.length}']})]);
    final ignoredService = service(ignored);
    await ignoredService.initialize();
    final ignoredItem = package('ignored');
    final ignoredPart = File('${ignoredService.game.parent.path}/.downloads/${ignoredItem.id}.zip.part')
      ..createSync(recursive: true);
    ignoredPart.writeAsBytesSync(prefix);
    await ignoredService.install(package: ignoredItem);
    expect(await File('${ignoredService.game.path}/data/fixture.txt').readAsString(), 'synthetic');
    ignoredService.dispose();
  });

  test('retries a transient response and isolates concurrent services', () async {
    final bytes = await fixtureZip();
    FixtureAdapter adapterFor(String id) => FixtureAdapter([
          (request) => ResponseBody.fromBytes(const [], 503),
          (request) => ResponseBody.fromBytes(bytes, 200,
              headers: {'content-length': ['${bytes.length}']}),
        ]);
    final first = service(adapterFor('one'));
    workspace2 = await Directory.systemTemp.createTemp('aura-transfer-two-');
    var initializeCalls = 0;
    messenger.setMockMethodCallHandler(paths, (call) async {
      initializeCalls++;
      return (initializeCalls == 1 ? workspace : workspace2!).path;
    });
    final second = service(adapterFor('two'));
    await first.initialize();
    await second.initialize();
    await Future.wait([first.install(package: package('one')), second.install(package: package('two'))]);
    expect(await File('${first.game.path}/data/fixture.txt').readAsString(), 'synthetic');
    expect(await File('${second.game.path}/data/fixture.txt').readAsString(), 'synthetic');
    first.dispose();
    second.dispose();
  });

  test('cancellation leaves a resumable partial and clears the job', () async {
    final controller = StreamController<Uint8List>();
    final adapter = FixtureAdapter([(request) => ResponseBody(controller.stream, 200,
        headers: {'content-length': ['100000']}, onClose: controller.close)]);
    final serviceUnderTest = service(adapter);
    await serviceUnderTest.initialize();
    final future = serviceUnderTest.install(package: package('cancel'));
    await Future<void>.delayed(const Duration(milliseconds: 20));
    serviceUnderTest.job!.cancel.cancel('test cancellation');
    await expectLater(future, throwsA(isA<DioException>()));
    expect(serviceUnderTest.job, isNull);
    serviceUnderTest.dispose();
  });
}
