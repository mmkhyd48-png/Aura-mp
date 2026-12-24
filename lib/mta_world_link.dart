import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:math';

import 'config.dart';
import 'mta_link.dart';

/// This API controls only resource-owned peds in the operator's reserved
/// sandbox. It does not authenticate or admit an official MTA player.
class MtaWorldActor {
  const MtaWorldActor(this.id, this.x, this.y, this.z, this.yaw, this.model);
  final int id, model;
  final double x, y, z, yaw;
}

class MtaWorldMessage {
  const MtaWorldMessage(this.id, this.actor, this.text);
  final int id, actor;
  final String text;
}

class MtaWorldSnapshot {
  const MtaWorldSnapshot._(
    this.sequence,
    this.localId,
    this.actors,
    this.chat,
    this.cursor,
    this.nativePlayers,
  );
  final int sequence, localId, cursor, nativePlayers;
  final List<MtaWorldActor> actors;
  final List<MtaWorldMessage> chat;
  MtaWorldActor get local => actors.firstWhere((a) => a.id == localId);

  static MtaWorldSnapshot parse(
    List<int> bytes,
    String id,
    int seq,
    int port,
    int previousCursor,
  ) {
    final envelope = jsonDecode(utf8.decode(bytes));
    if (envelope is! List || envelope.length != 1 || envelope.first is! Map) {
      throw const FormatException();
    }
    final data = envelope.first as Map;
    int integer(Object? n, int min, int max) {
      if (n is! int || n < min || n > max) throw const FormatException();
      return n;
    }

    double number(Object? n, double min, double max) {
      if (n is! num || !n.isFinite || n < min || n > max) {
        throw const FormatException();
      }
      return n.toDouble();
    }

    if (data['api'] != 1 ||
        data['id'] != id ||
        data['seq'] != seq ||
        data['port'] != port ||
        data['dimension'] != 65001) {
      throw const FormatException();
    }
    final localId = integer(data['localId'], 1, 16);
    final cursor = integer(data['cursor'], previousCursor, 2147483647);
    final players = integer(data['nativePlayers'], 0, 65535);
    final rawActors = data['actors'];
    // Lua MTA JSON encodes an empty table as an array or object depending
    // on the serializer version. Only the empty chat collection allows it.
    final rawChat = data['chat'] is Map && (data['chat'] as Map).isEmpty
        ? <Object>[]
        : data['chat'];
    if (rawActors is! List ||
        rawActors.isEmpty ||
        rawActors.length > 16 ||
        rawChat is! List ||
        rawChat.length > 32) {
      throw const FormatException();
    }
    final actors = <MtaWorldActor>[];
    final seen = <int>{};
    for (final a in rawActors) {
      if (a is! Map) throw const FormatException();
      final actorId = integer(a['id'], 1, 16);
      if (!seen.add(actorId)) throw const FormatException();
      actors.add(
        MtaWorldActor(
          actorId,
          number(a['x'], 1575.99, 1624.01),
          number(a['y'], -2524.01, -2475.99),
          number(a['z'], 13.54, 13.56),
          number(a['yaw'], 0, 360),
          integer(a['model'], 7, 7),
        ),
      );
    }
    if (!seen.contains(localId)) throw const FormatException();
    final chat = <MtaWorldMessage>[];
    var last = previousCursor;
    for (final m in rawChat) {
      if (m is! Map) throw const FormatException();
      final messageId = integer(m['id'], last + 1, cursor);
      final sender = integer(m['actor'], 1, 16);
      final message = m['text'];
      if (message is! String || !validChat(message)) {
        throw const FormatException();
      }
      chat.add(MtaWorldMessage(messageId, sender, message));
      last = messageId;
    }
    return MtaWorldSnapshot._(
      seq,
      localId,
      List.unmodifiable(actors),
      List.unmodifiable(chat),
      cursor,
      players,
    );
  }

  static bool validChat(String value) =>
      value.trim().isNotEmpty &&
      utf8.encode(value).length <= 160 &&
      !value.codeUnits.any((c) => c < 32 || c == 127);
}

class MtaWorldRateLimited extends MtaLinkError {
  const MtaWorldRateLimited()
    : super('Wait a moment before moving or chatting.');
}

class MtaWorldLink {
  factory MtaWorldLink(
    Server server,
    int webPort,
    String account,
    String password,
  ) {
    if (server.engine != Engine.mta ||
        server.requiresVac ||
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
        account.length > 64 ||
        !RegExp(r'^aura_[a-zA-Z0-9_]+$').hasMatch(account) ||
        password.isEmpty ||
        utf8.encode(password).length > 1024) {
      throw const MtaLinkError(
        'Check the web port and dedicated aura_ account.',
      );
    }
    final endpoint = Uri(
      scheme: server.host == '127.0.0.1' ? 'http' : 'https',
      host: server.host,
      port: webPort,
      path: '/aura_world/v1/',
    );
    return MtaWorldLink._(
      server.port,
      endpoint,
      'Basic ${base64Encode(utf8.encode('$account:$password'))}',
    );
  }

  MtaWorldLink._(this._port, this._base, this._auth);

  final int _port;
  final Uri _base;
  final HttpClient _http = HttpClient()
    ..connectionTimeout = const Duration(seconds: 4)
    ..autoUncompress = false
    ..findProxy = ((_) => 'DIRECT');
  final String _id = _sessionId();
  String _auth;
  int _seq = 0, _cursor = 0;
  int? _localId;
  bool _closed = false, _attempted = false, _opened = false, _failed = false;
  Future<MtaWorldSnapshot>? _pending;
  Future<void>? _closing;

  static String _sessionId() {
    final random = Random.secure();
    return List.generate(
      16,
      (_) => random.nextInt(256).toRadixString(16).padLeft(2, '0'),
    ).join();
  }

  Future<MtaWorldSnapshot> open() {
    if (_attempted || _closed) {
      throw const MtaLinkError('World connection already used.');
    }
    _attempted = true;
    return _exchange('open', const {});
  }

  Future<MtaWorldSnapshot> step(double dx, double dy, {String? chat}) {
    if (!_opened || _closed || _failed || _pending != null) {
      throw const MtaLinkError('World connection is not ready.');
    }
    if (!dx.isFinite ||
        !dy.isFinite ||
        dx.abs() > 1 ||
        dy.abs() > 1 ||
        (chat != null && !MtaWorldSnapshot.validChat(chat))) {
      throw const MtaLinkError('Invalid movement or chat message.');
    }
    return _exchange('step', {'dx': dx, 'dy': dy, 'chat': ?chat});
  }

  Future<MtaWorldSnapshot> _exchange(
    String action,
    Map<String, Object> fields,
  ) {
    final seq = _seq++;
    if (seq >= 2147483647) throw const MtaLinkError('Reconnect to the world.');
    return _pending = _request(action, seq, fields)
        .then((bytes) {
          final snapshot = MtaWorldSnapshot.parse(
            bytes,
            _id,
            seq,
            _port,
            _cursor,
          );
          if (_localId != null && _localId != snapshot.localId) {
            throw const FormatException();
          }
          _localId = snapshot.localId;
          _cursor = snapshot.cursor;
          _opened = true;
          return snapshot;
        })
        .onError((Object err, StackTrace stack) {
          if (err is MtaWorldRateLimited && action == 'step') throw err;
          _failed = true;
          if (err is MtaLinkError) throw err;
          throw const MtaLinkError('Invalid or mismatched world response.');
        })
        .whenComplete(() => _pending = null);
  }

  Future<List<int>> _request(
    String action,
    int seq,
    Map<String, Object> fields,
  ) async {
    Future<List<int>> post() async {
      final req = await _http.postUrl(_base.resolve(action));
      req.followRedirects = false;
      req.headers.contentType = ContentType.json;
      req.headers.set(HttpHeaders.authorizationHeader, _auth);
      final body = utf8.encode(
        jsonEncode({
          'id': _id,
          'seq': seq,
          'port': _port,
          'cursor': _cursor,
          ...fields,
        }),
      );
      req.contentLength = body.length;
      req.add(body);
      final response = await req.close();
      final code = response.statusCode;
      final bytes = <int>[];
      await for (final chunk in response) {
        if (bytes.length + chunk.length > 32768) throw const FormatException();
        bytes.addAll(chunk);
      }
      switch (code) {
        case 401:
        case 403:
          throw const MtaLinkError(
            'World access denied. Check the dedicated account and operator permission.',
          );
        case 404:
          throw const MtaLinkError(
            'This server does not offer the Aura World resource.',
          );
        case 409:
          throw const MtaLinkError(
            'World session expired or conflicted. Reconnect in 16 seconds.',
          );
        case 429:
          throw const MtaWorldRateLimited();
        case 503:
          throw const MtaLinkError('The Aura world is full or unavailable.');
      }
      if (code != (action == 'close' ? 204 : 200)) {
        throw const MtaLinkError('The server rejected the world request.');
      }
      return bytes;
    }

    try {
      return await post().timeout(Duration(seconds: action == 'close' ? 2 : 5));
    } on TimeoutException {
      throw const MtaLinkError('The Aura world did not respond in time.');
    } on TlsException {
      throw const MtaLinkError(
        'Secure connection failed. Check the HTTPS certificate.',
      );
    } on IOException {
      throw const MtaLinkError('Could not reach the Aura world.');
    }
  }

  Future<void> close() {
    _closed = true;
    return _closing ??= _close();
  }

  Future<void> _close() async {
    try {
      try {
        await _pending;
      } on Exception {
        /* The open may have reached the server. */
      }
      if (_attempted && _seq <= 2147483647) {
        await _request('close', _seq++, const {});
      }
    } on Exception {
      // The resource removes the ped after its finite lease if close is lost.
    } finally {
      _auth = '';
      _http.close(force: true);
    }
  }
}
