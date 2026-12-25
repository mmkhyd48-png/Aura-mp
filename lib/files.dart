import 'dart:convert';
import 'dart:io';
import 'dart:async';
import 'dart:isolate';

import 'package:archive/archive_io.dart';
import 'package:crypto/crypto.dart';
import 'package:dio/dio.dart';
import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:path_provider/path_provider.dart';

class Package {
  const Package(
    this.id,
    this.name,
    this.version,
    this.size,
    this.url,
    this.target,
    this.checksum,
    this.description, {
    this.gameResources = false,
  });
  final bool gameResources;
  final String id, name, version, url, target, checksum, description;
  final double size;
  factory Package.fromJson(Map<String, dynamic> j) {
    final id = j['id'] as String;
    final url = j['url'] as String;
    final checksum = (j['sha256'] as String? ?? '').toLowerCase();
    if (!RegExp(r'^[a-zA-Z0-9._-]+$').hasMatch(id) ||
        (checksum.isNotEmpty &&
            !RegExp(r'^[a-f0-9]{64}$').hasMatch(checksum))) {
      throw const FormatException('Invalid package ID or checksum');
    }
    return Package(
      id,
      j['name'] as String,
      j['version'] as String,
      (j['sizeMB'] as num).toDouble(),
      url,
      j['target'] == 'modloader' ? 'modloader' : '',
      checksum,
      j['description'] as String? ?? '',
      gameResources: j['gameResources'] == true,
    );
  }
}

class DownloadJob {
  DownloadJob(this.label, {this.packageId});
  final String? packageId;
  final String label;
  final cancel = CancelToken();
  double? progress;
  double speed = 0;
  String phase = 'Downloading';
  bool get canCancel => phase != 'Installing' && !cancel.isCancelled;
}

class DownloadService extends ChangeNotifier {
  DownloadService({Dio? dio}) : _dio = dio ?? Dio(
    BaseOptions(
      connectTimeout: const Duration(seconds: 15),
      receiveTimeout: const Duration(seconds: 30),
    ),
  );
  final Dio _dio;
  static const requiredFolders = [
    'anim',
    'audio',
    'data',
    'models',
    'texdb',
    'SAMP',
    'modloader',
  ];
  late final Directory game;
  Set<String> found = {};
  bool hasFlatNativeMap = false;
  Map<String, bool> mods = {};
  List<Package> packages = [];
  Map<String, String> installed = {};
  DownloadJob? job;
  bool _disposed = false;

  @override
  void notifyListeners() {
    if (!_disposed) super.notifyListeners();
  }

  @override
  void dispose() {
    _disposed = true;
    if (job?.canCancel ?? false) job!.cancel.cancel('Launcher closed');
    _dio.close(force: true);
    super.dispose();
  }

  Future<void> initialize() async {
    final documents = await getApplicationDocumentsDirectory();
    game = await Directory(
      '${documents.path}/Aura MP/Game',
    ).create(recursive: true);
    final state = File('${game.parent.path}/packages.json');
    try {
      installed = (jsonDecode(await state.readAsString()) as Map)
          .cast<String, String>();
    } catch (_) {
      installed = {};
    }
    await scan();
  }

  Future<void> scan() async {
    final entries = await game.list().toList();
    final flatFiles = entries.whereType<File>()
        .map((entry) => _basename(entry.path).toLowerCase()).toSet();
    hasFlatNativeMap = ['.ide', '.ipl', '.img', '.col'].every(
      (extension) => flatFiles.any((name) => name.endsWith(extension)),
    );
    final names = entries
        .whereType<Directory>()
        .map((entry) => _basename(entry.path).toLowerCase())
        .toSet();
    found = requiredFolders
        .where((name) => names.contains(name.toLowerCase()))
        .toSet();
    final result = <String, bool>{};
    for (final enabled in [true, false]) {
      final directory = await _modRoot(enabled);
      if (!await directory.exists()) continue;
      await for (final item in directory.list(followLinks: false)) {
        if (item is Directory) {
          result.putIfAbsent(_basename(item.path), () => enabled);
        }
      }
    }
    mods = Map.fromEntries(
      result.entries.toList()..sort((a, b) => a.key.compareTo(b.key)),
    );
    notifyListeners();
  }

  /// Reinstalls authorized packages whose recorded version no longer matches
  /// the on-disk game layout. A package is only considered for repair when it
  /// is already installed; this never downloads a resource implicitly from an
  /// untrusted manifest.
  Future<void> repairInstalled() async {
    for (final package in gamePackages) {
      if (installed[package.id] == package.version &&
          found.length != requiredFolders.length) {
        await install(package: package);
        await scan();
      }
    }
  }

  Future<Directory> _modRoot(bool enabled) async {
    if (!enabled) return Directory('${game.parent.path}/Disabled Mods');
    await for (final entry in game.list(followLinks: false)) {
      if (entry is Directory &&
          _basename(entry.path).toLowerCase() == 'modloader') {
        return entry;
      }
    }
    return Directory('${game.path}/modloader');
  }

  Future<void> toggle(String name, bool enabled) async {
    if (job != null) {
      throw StateError('Wait for the current installation to finish.');
    }
    final source = await _modRoot(!enabled);
    final target = await _modRoot(enabled);
    await target.create(recursive: true);
    final destination = '${target.path}/$name';
    if (await FileSystemEntity.type(destination) !=
        FileSystemEntityType.notFound) {
      throw StateError(
        'A mod with this name already exists at the destination.',
      );
    }
    await Directory('${source.path}/$name').rename(destination);
    await scan();
  }

  Future<bool> loadManifest(String url) async {
    List<Package> parse(Object? raw, {required bool bundled}) {
      final value = raw is String ? jsonDecode(raw) : raw;
      final platform = Platform.isAndroid ? 'android' : 'ios';
      final result = <Package>[];
      final ids = <String>{};
      for (final entry in (value as Map)['packages'] as List) {
        final item = (entry as Map).cast<String, dynamic>();
        final targets = item['platforms'] ?? item['platform'] ?? 'all';
        final allowed = targets is List ? targets : [targets];
        if (!allowed.contains('all') && !allowed.contains(platform)) continue;
        final package = Package.fromJson(item);
        if (!(bundled && package.url.startsWith('asset:'))) {
          _zipUri(package.url);
        }
        if (package.gameResources &&
            (package.target.isNotEmpty ||
                Uri.tryParse(package.url)?.scheme != 'https' ||
                package.checksum.isEmpty ||
                !package.size.isFinite ||
                package.size <= 0)) {
          throw const FormatException(
            'Game resources require HTTPS, SHA-256 and a positive size.',
          );
        }
        if (!ids.add(package.id)) {
          throw const FormatException('Duplicate package ID');
        }
        result.add(package);
      }
      return result;
    }

    final bundled = parse(
      await rootBundle.loadString('assets/default_manifest.json'),
      bundled: true,
    );
    if (packages.isEmpty || url.trim().isEmpty) {
      packages = bundled;
      notifyListeners();
    }
    if (url.trim().isEmpty) return true;

    try {
      _webUri(url);
      packages = parse((await _dio.get<Object>(url)).data, bundled: false);
      notifyListeners();
      return true;
    } catch (_) {
      packages = bundled;
      notifyListeners();
      return false;
    }
  }

  List<Package> get gamePackages =>
      packages.where((package) => package.gameResources).toList();

  /// Import a split game pack in the selected order. Each archive is
  /// independently transactional; earlier completed parts remain on failure.
  Future<void> installLocalArchives(List<String> paths) async {
    for (final path in paths) {
      await install(path: path);
    }
  }

  Future<void> install({
    Package? package,
    String? url,
    String? path,
    bool folder = false,
  }) async {
    if (job != null) {
      throw StateError('An installation is already in progress.');
    }
    final source = package?.url ?? url;
    final bundled = package != null && package.url.startsWith('asset:');
    if (source != null && !bundled) _zipUri(source);
    final current = DownloadJob(
      package?.name ?? (folder ? 'Game folder' : 'ZIP archive'),
      packageId: package?.id,
    );
    job = current;
    notifyListeners();
    Directory? temporary;
    void checkCancel() {
      if (current.cancel.isCancelled) throw current.cancel.cancelError!;
    }

    try {
      temporary = await (await getTemporaryDirectory()).createTemp('aura-');
      final persistent = package != null && !bundled
          ? Directory('${game.parent.path}/.downloads')
          : null;
      await persistent?.create(recursive: true);
      final localZip =
          path ??
          (persistent == null
              ? '${temporary.path}/download.zip'
              : '${persistent.path}/${package!.id}.zip');
      if (bundled) {
        final data = await rootBundle.load(source!.substring(6));
        await File(localZip).writeAsBytes(
          data.buffer.asUint8List(data.offsetInBytes, data.lengthInBytes),
        );
      } else if (source != null) {
        await _downloadResumable(source, localZip, current);
      }
      checkCancel();
      if (package != null && package.checksum.isNotEmpty) {
        current.phase = 'Verifying SHA-256';
        current.progress = null;
        notifyListeners();
        final digest = await sha256
            .bind(
              File(localZip).openRead().map((chunk) {
                checkCancel();
                return chunk;
              }),
            )
            .first;
        if (digest.toString() != package.checksum) {
          throw const FormatException('SHA-256 verification failed.');
        }
      }
      checkCancel();
      current.phase = folder ? 'Copying folder' : 'Extracting';
      current.progress = 0;
      notifyListeners();
      final staging = '${temporary.path}/staging';
      await _stage((localZip, staging, folder), current);
      checkCancel();
      current.phase = 'Installing';
      current.progress = null;
      notifyListeners();
      final destination = package?.target == 'modloader'
          ? await _modRoot(true)
          : game;
      await compute(_commit, (staging, destination.path));
      if (package != null) {
        final next = {...installed, package.id: package.version};
        final state = File('${game.parent.path}/packages.json');
        await (await File(
          '${state.path}.tmp',
        ).writeAsString(jsonEncode(next), flush: true)).rename(state.path);
        installed = next;
      }
      await scan();
    } finally {
      try {
        if (temporary != null) await temporary.delete(recursive: true);
      } finally {
        job = null;
        notifyListeners();
      }
    }
  }

  Future<void> _downloadResumable(
    String source,
    String destination,
    DownloadJob current,
  ) async {
    final partial = File('$destination.part');
    var offset = await partial.exists() ? await partial.length() : 0;
    final watch = Stopwatch()..start();
    Future<Response<ResponseBody>> fetchRequest({Map<String, String>? headers}) async {
      for (var attempt = 0; ; attempt++) {
        try {
          return await _dio.get<ResponseBody>(
            source,
            options: Options(
              responseType: ResponseType.stream,
              headers: headers,
              validateStatus: (status) => status != null && status < 400,
            ),
            cancelToken: current.cancel,
          );
        } on DioException catch (error) {
          final retryable = error.response?.statusCode != null &&
              error.response!.statusCode! >= 500;
          if (!retryable || attempt >= 2 || current.cancel.isCancelled) rethrow;
          await Future<void>.delayed(const Duration(milliseconds: 10));
        }
      }
    }
    var response = await fetchRequest(
      headers: offset > 0 ? {'Range': 'bytes=$offset-'} : null,
    );
    // Servers that ignore Range must restart safely rather than append a
    // second copy of the archive.
    if (offset > 0 && response.statusCode != HttpStatus.partialContent) {
      offset = 0;
      await partial.writeAsBytes(const []);
      response = await fetchRequest();
    } else if (offset > 0) {
      final contentRange = response.headers.value('content-range');
      final match = contentRange == null
          ? null
          : RegExp(r'^bytes (\d+)-(\d+)/(\d+)$').firstMatch(contentRange);
      final start = match == null ? null : int.tryParse(match.group(1)!);
      final end = match == null ? null : int.tryParse(match.group(2)!);
      final rangeTotal = match == null ? null : int.tryParse(match.group(3)!);
      if (start == null || start != offset || end == null || rangeTotal == null ||
          end < start || rangeTotal <= end) {
        throw const FormatException('Server returned an invalid Content-Range.');
      }
    }
    final totalHeader = int.tryParse(
      response.headers.value(Headers.contentLengthHeader) ?? '',
    );
    final rangeTotal = int.tryParse(
      response.headers.value('content-range')?.split('/').last ?? '',
    );
    final total =
        rangeTotal ??
        ((offset > 0 && response.statusCode == HttpStatus.partialContent)
            ? offset + (totalHeader ?? 0)
            : (totalHeader ?? 0));
    final output = partial.openWrite(
      mode: offset > 0 ? FileMode.append : FileMode.write,
    );
    var received = offset;
    try {
      await for (final chunk in response.data!.stream) {
        if (current.cancel.isCancelled) throw current.cancel.cancelError!;
        output.add(chunk);
        received += chunk.length;
        current.progress = total > 0 ? (received / total).clamp(0.0, 1.0) : null;
        current.speed =
            received /
            1000000 /
            (watch.elapsedMilliseconds.clamp(1, 1 << 31) / 1000);
        notifyListeners();
      }
    } finally {
      await output.close();
    }
    if (total > 0 && received < total) {
      throw const FormatException(
        'Download ended before the archive was complete.',
      );
    }
    await partial.rename(destination);
  }

  Future<void> _stage((String, String, bool) args, DownloadJob current) async {
    final receiver = ReceivePort();
    final errors = ReceivePort();
    final done = Completer<void>();
    final subscriptions = [
      receiver.listen((message) {
        if (done.isCompleted) return;
        if (message is double) {
          current.progress = message.clamp(0.0, 1.0);
          notifyListeners();
        } else if (message == 'complete') {
          done.complete();
        } else if (message is String) {
          done.completeError(FormatException(message));
        } else if (message == null) {
          done.completeError(StateError('Archive worker stopped.'));
        }
      }),
      errors.listen((message) {
        if (!done.isCompleted) {
          done.completeError(StateError((message as List).first.toString()));
        }
      }),
    ];
    Isolate? worker;
    try {
      worker = await Isolate.spawn(
        _extract,
        (args, receiver.sendPort),
        onError: errors.sendPort,
        onExit: receiver.sendPort,
      );
      await Future.any([
        done.future,
        current.cancel.whenCancel.then<void>((error) => throw error),
      ]);
    } finally {
      worker?.kill(priority: Isolate.immediate);
      for (final subscription in subscriptions) {
        await subscription.cancel();
      }
      receiver.close();
      errors.close();
    }
  }
}

Uri _webUri(String value) {
  final uri = Uri.parse(value);
  if (!['https', 'http'].contains(uri.scheme) ||
      uri.host.isEmpty ||
      uri.userInfo.isNotEmpty) {
    throw const FormatException('Enter an HTTP or HTTPS URL.');
  }
  return uri;
}

Uri _zipUri(String value) {
  final uri = _webUri(value);
  if (!uri.path.toLowerCase().endsWith('.zip')) {
    throw const FormatException('Enter a direct .zip URL.');
  }
  return uri;
}

String _basename(String path) =>
    path.split(Platform.pathSeparator).where((part) => part.isNotEmpty).last;

void _extract(((String, String, bool), SendPort) message) {
  final (args, progress) = message;
  try {
    _stageFiles(args, progress);
    progress.send('complete');
  } catch (error) {
    progress.send(error.toString());
  }
}

void _stageFiles((String, String, bool) args, SendPort progress) {
  final (source, storage, folder) = args;
  Directory(storage).createSync(recursive: true);
  if (folder) {
    final entries = Directory(
      source,
    ).listSync(recursive: true, followLinks: false);
    var count = 0;
    for (final entry in entries) {
      final relative = entry.path.substring(
        source.endsWith('/') ? source.length : source.length + 1,
      );
      final target = '$storage/$relative';
      if (entry is Directory) Directory(target).createSync(recursive: true);
      if (entry is File) {
        File(target).parent.createSync(recursive: true);
        entry.copySync(target);
      }
      progress.send(++count / entries.length);
    }
  } else {
    final input = InputFileStream(source);
    try {
      final archive = ZipDecoder().decodeStream(input);
      if (archive.isEmpty) {
        throw const FormatException('The ZIP archive is empty.');
      }
      var total = 0;
      for (final entry in archive) {
        total += entry.size;
        if (total > 20 * 1024 * 1024 * 1024 || archive.length > 100000) {
          throw const FormatException(
            'Archive exceeds the installation limits.',
          );
        }
      }
      var completed = 0;
      var lastPercent = -1;
      for (final entry in archive) {
        final name = entry.name.replaceAll('\\', '/');
        final parts = name.split('/').where((part) => part.isNotEmpty).toList();
        if (entry.isSymbolicLink ||
            name.startsWith('/') ||
            parts.isEmpty ||
            parts.any(
              (part) =>
                  part == '..' ||
                  part == '.' ||
                  part.contains(':') ||
                  part.contains(String.fromCharCode(0)),
            )) {
          throw const FormatException('Archive contains an unsafe path.');
        }
        final target = '$storage/${parts.join('/')}';
        if (entry.isFile) {
          File(target).parent.createSync(recursive: true);
          final output = OutputFileStream(target);
          try {
            entry.writeContent(output);
          } finally {
            output.closeSync();
          }
          final outputFile = File(target);
          if (outputFile.lengthSync() != entry.size) {
            throw const FormatException('Incomplete archive entry.');
          }
          final file = outputFile.openSync();
          try {
            var checksum = 0;
            for (
              var chunk = file.readSync(1024 * 1024);
              chunk.isNotEmpty;
              chunk = file.readSync(1024 * 1024)
            ) {
              checksum = getCrc32(chunk, checksum);
            }
            if (checksum != entry.crc32) {
              throw const FormatException(
                'Archive entry failed CRC verification.',
              );
            }
          } finally {
            file.closeSync();
          }
        } else {
          Directory(target).createSync(recursive: true);
        }
        final fraction = ++completed / archive.length;
        final percent = (fraction * 100).floor();
        if (percent != lastPercent) {
          lastPercent = percent;
          progress.send(fraction);
        }
      }
    } finally {
      input.closeSync();
    }
  }
}

void _commit((String, String) paths) {
  final (source, destination) = paths;
  final backup = Directory(destination).parent.createTempSync('.aura-backup-');
  final createdFiles = <File>[];
  final createdDirs = <Directory>[];
  final moved = <(File, String)>[];
  void merge(Directory from, Directory into) {
    final type = FileSystemEntity.typeSync(into.path, followLinks: false);
    if (type == FileSystemEntityType.notFound) {
      into.createSync();
      createdDirs.add(into);
    } else if (type != FileSystemEntityType.directory) {
      throw FileSystemException('Expected a directory', into.path);
    }
    for (final entry in from.listSync(followLinks: false)) {
      final target = '${into.path}/${_basename(entry.path)}';
      if (entry is Directory) {
        merge(entry, Directory(target));
      } else if (entry is File) {
        final existing = FileSystemEntity.typeSync(target, followLinks: false);
        if (existing == FileSystemEntityType.file) {
          final saved = File(
            target,
          ).renameSync('${backup.path}/${moved.length}');
          moved.add((saved, target));
        } else if (existing != FileSystemEntityType.notFound) {
          throw FileSystemException('Expected a regular file', target);
        }
        createdFiles.add(File(target));
        entry.copySync(target);
      }
    }
  }

  var cleanup = true;
  try {
    merge(Directory(source), Directory(destination));
  } catch (_) {
    cleanup = false;
    for (final file in createdFiles.reversed) {
      if (file.existsSync()) file.deleteSync();
    }
    for (final (saved, target) in moved.reversed) {
      saved.renameSync(target);
    }
    for (final directory in createdDirs.reversed) {
      directory.deleteSync();
    }
    cleanup = true;
    rethrow;
  } finally {
    if (cleanup) backup.deleteSync(recursive: true);
  }
}
