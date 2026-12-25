import 'dart:io';

import 'package:flutter/services.dart';

import 'config.dart';

class LaunchService {
  static const _client = MethodChannel('com.auramp.launcher/client');
  static final _packageId = RegExp(r'^[a-zA-Z]\w*(\.[a-zA-Z]\w*)+$');

  static bool validPackageId(String value) =>
      value.length <= 255 && _packageId.hasMatch(value);

  // A launch intent only tells us whether Android can find a launcher
  // activity. It cannot establish that VAC is enabled or authorize a join.
  Future<bool?> hasValriseClient(String packageId) async {
    if (!validPackageId(packageId)) return false;
    try {
      return await _client.invokeMethod<bool>('hasValriseClient', packageId);
    } on MissingPluginException {
      return null;
    } on PlatformException {
      return null;
    }
  }

  Future<bool> hasGameDirectory(String directory) async =>
      await _client.invokeMethod<bool>('gameDirectoryReady', directory) ??
      false;

  Future<String?> gameDirectoryValidationError(String directory) async {
    try {
      return await _client.invokeMethod<String>('gameDirectoryValidationError', directory);
    } on MissingPluginException {
      // Older Android hosts validate during native session creation.
      return null;
    }
  }

  Future<void> online(Server server, String nickname, String directory) async {
    if (server.requiresVac) {
      throw UnsupportedError(
        'This server requires the official VAC-enabled Valrise client.',
      );
    }
    // The existing native playServer method always opens the SA-MP client.
    if (server.engine == Engine.mta) {
      throw UnsupportedError('MTA gameplay transport is unavailable.');
    }
    await _client.invokeMethod<void>('playServer', {
      'host': server.host,
      'port': server.port,
      'nickname': nickname,
      'gameDir': directory,
    });
  }

  Future<void> playImportedWorld(String directory) =>
      _client.invokeMethod<void>('playGameDirectory', {
        'gameDir': directory,
        'x': 1910.64,
        'y': -1395.5,
        'z': 19.5457,
        'interior': 0,
      });

  Future<bool> offline() async => Platform.isAndroid && await _invoke('gta');

  Future<bool> _invoke(String method) async {
    try {
      return await _client.invokeMethod<bool>(method) ?? false;
    } catch (_) {
      return false;
    }
  }
}
