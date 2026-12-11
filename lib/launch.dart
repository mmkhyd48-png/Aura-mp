import 'dart:io';

import 'package:flutter/services.dart';
import 'package:url_launcher/url_launcher.dart';

import 'config.dart';

class LaunchService {
  static const _android = MethodChannel('com.auramp.launcher/client');
  Future<bool> online(Server server, String nickname) async {
    final uri = Uri(
      scheme: 'samp',
      host: server.host,
      port: server.port,
      queryParameters: {'nickname': nickname},
    );
    try {
      if (await launchUrl(uri, mode: LaunchMode.externalApplication)) {
        return true;
      }
    } catch (_) {
      // Try the Android client's package entry point next.
    }
    if (!Platform.isAndroid) return false;
    return _invoke('samp', uri.toString());
  }

  Future<bool> offline() async => Platform.isAndroid && await _invoke('gta');

  Future<bool> _invoke(String method, [String? uri]) async {
    try {
      return await _android.invokeMethod<bool>(method, uri) ?? false;
    } catch (_) {
      return false;
    }
  }
}
