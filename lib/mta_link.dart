import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:math';

import 'config.dart';

class MtaLinkError implements Exception {
  const MtaLinkError(this.message);
  final String message;
}

class MtaSnapshot {
  const MtaSnapshot._(
    this.name,
    this.version,
    this.mode,
    this.map,
    this.players,
    this.capacity,
    this.links,
    this.clock,
    this.weather,
  );

  final String name, version, mode, map, clock;
  final int players, capacity, links, weather;

  static MtaSnapshot parse(List<int> bytes, String id, int seq, int port) {
    // MTA toJSON wraps a single table in a one-element array.
    final envelope = jsonDecode(utf8.decode(bytes));
    if (envelope is! List ||
        envelope.length != 1 ||
        envelope.first is! Map<String, dynamic>) {
      throw const FormatException();
    }
    final data = envelope.first as Map<String, dynamic>;
    int number(String key, int min, int max) {
      final value = data[key];
      if (value is! int || value < min || value > max) {
        throw const FormatException();
      }
      return value;
    }

    String field(String key) {
      final value = data[key];
      if (value is! String || value.length > 512) throw const FormatException();
      return value;
    }

    if (data['id'] != id || data['seq'] != seq || data['port'] != port) {
      throw const FormatException();
    }
    final capacity = number('capacity', 1, 65535);
    final hour = number('hour', 0, 23).toString().padLeft(2, '0');
    final minute = number('minute', 0, 59).toString().padLeft(2, '0');
    return MtaSnapshot._(
      field('name'),
      field('version'),
      field('mode'),
      field('map'),
      number('players', 0, capacity),
      capacity,
      number('links', 1, 64),
      '$hour:$minute',
      number('weather', 0, 255),
    );
  }
}

// MTA Resource Web Access. This connection has no native player privileges.
class MtaLink {
  factory MtaLink(Server server, int webPort, String account, String password) {
    if (server.engine != Engine.mta ||
        server.port < 1 ||
        server.port > 65535 ||
        webPort < 1 ||
        webPort > 65535 ||
        server.host.length > 253 ||
        !server.host
            .split('.')
            .every(
              (label) => RegExp(
                r'^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$',
                caseSensitive: false,
              ).hasMatch(label),
            ) ||
        !RegExp(r'^aura_[a-zA-Z0-9_]+$').hasMatch(account) ||
        password.isEmpty) {
      throw const MtaLinkError(
        'Check the web port and dedicated aura_ account.',
      );
    }
    final base = Uri(
      scheme: server.host == '127.0.0.1' ? 'http' : 'https',
      host: server.host,
      port: webPort,
      path: '/aura_link/v1/',
    );
    return MtaLink._(
      server.port,
      base,
      'Basic ${base64Encode(utf8.encode('$account:$password'))}',
    );
  }

  MtaLink._(this._port, this._base, this._auth);

  final int _port;
  final Uri _base;
  final HttpClient _http = HttpClient()
    ..connectionTimeout = const Duration(seconds: 4)
    ..autoUncompress = false;
  final String _id = _sessionId();
  String _auth;
  int _seq = 0;
  bool _closed = false;
  bool _opened = false;
  Future<MtaSnapshot>? _pending;

  static String _sessionId() {
    final random = Random.secure();
    return List.generate(
      16,
      (_) => random.nextInt(256).toRadixString(16).padLeft(2, '0'),
    ).join();
  }

  Future<List<int>> _post(String action, int seq) async {
    final request = await _http.postUrl(_base.resolve(action));
    request.followRedirects = false;
    request.headers.contentType = ContentType.json;
    request.headers.set(HttpHeaders.authorizationHeader, _auth);
    final body = utf8.encode(
      jsonEncode({'id': _id, 'seq': seq, 'port': _port}),
    );
    request.contentLength = body.length;
    request.add(body);
    final response = await request.close();
    switch (response.statusCode) {
      case 401:
      case 403:
        throw const MtaLinkError(
          'Access denied. Check your dedicated account and the server permissions.',
        );
      case 409:
        throw const MtaLinkError(
          'Check the game port. If a session is active or expired, wait 16 seconds and reconnect.',
        );
      case 503:
        throw const MtaLinkError('The server is at its connection limit.');
    }
    if (response.statusCode != (action == 'close' ? 204 : 200)) {
      throw const MtaLinkError(
        'The server did not accept the Aura resource request.',
      );
    }
    final bytes = <int>[];
    await for (final chunk in response) {
      if (bytes.length + chunk.length > 8192) throw const FormatException();
      bytes.addAll(chunk);
    }
    return bytes;
  }

  // Coalesce refreshes. The server grants one lease per account.
  Future<MtaSnapshot> refresh() {
    if (_closed) throw const MtaLinkError('Connection closed.');
    return _pending ??= _refresh().whenComplete(() => _pending = null);
  }

  Future<MtaSnapshot> _refresh() async {
    final seq = _seq++;
    try {
      final bytes = await _post(
        seq == 0 ? 'open' : 'pulse',
        seq,
      ).timeout(const Duration(seconds: 5));
      final snapshot = MtaSnapshot.parse(bytes, _id, seq, _port);
      _opened = true;
      return snapshot;
    } on MtaLinkError {
      rethrow;
    } on FormatException {
      throw const MtaLinkError(
        'Invalid or mismatched response from the Aura resource.',
      );
    } on TimeoutException {
      throw const MtaLinkError('The MTA resource did not respond in time.');
    } on TlsException {
      throw const MtaLinkError(
        'Secure connection failed. Check the HTTPS endpoint and certificate.',
      );
    } on IOException {
      throw const MtaLinkError(
        'Could not reach the MTA resource. Check the host and web port.',
      );
    }
  }

  Future<void> close() async {
    if (_closed) return;
    _closed = true;
    try {
      await _pending;
      if (_opened) {
        await _post('close', _seq).timeout(const Duration(seconds: 2));
      }
    } on Exception {
      // A lost connection expires on the server even when close cannot arrive.
    } finally {
      _auth = '';
      _http.close(force: true);
    }
  }
}
