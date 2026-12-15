import 'dart:io';

import 'package:flutter/services.dart';

import 'config.dart';

class LaunchService {
  static const _client = MethodChannel('com.auramp.launcher/client');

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

  Future<void> online(Server server, String nickname, String directory) =>
      _client.invokeMethod<void>('playServer', {
        'host': server.host,
        'port': server.port,
        'nickname': nickname,
        'gameDir': directory,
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
