import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'config.dart';

class ServerStatus {
  const ServerStatus(
    this.name,
    this.players,
    this.capacity,
    this.ping,
    this.mode,
    this.language,
    this.password,
    this.rules,
  );
  final String name, mode, language;
  final int players, capacity, ping;
  final bool password;
  final Map<String, String> rules;
}

class ServerQueryService {
  Future<ServerStatus?> query(
    Server server, {
    bool includeRules = false,
  }) async {
    try {
      final addresses = await InternetAddress.lookup(
        server.host,
        type: InternetAddressType.IPv4,
      ).timeout(const Duration(seconds: 2));
      final ip = addresses.first;
      if (server.engine == Engine.mta) {
        final (data, ping) = await _send(
          ip,
          server.port + 123,
          [115],
          (bytes) =>
              bytes.length >= 4 &&
              ascii.decode(bytes.sublist(0, 4), allowInvalid: true) == 'EYE1',
        );
        final reader = _Packet(data, 4);
        if (reader.ase() != 'mta') return null;
        final port = reader.ase();
        if (int.tryParse(port) != server.port) return null;
        final name = reader.ase();
        final mode = reader.ase();
        final map = reader.ase();
        final version = reader.ase();
        final passwordField = reader.ase();
        final password =
            passwordField == '1' || passwordField == String.fromCharCode(1);
        final players = int.parse(reader.ase());
        final capacity = int.parse(reader.ase());
        final rules = <String, String>{'Map': map, 'Version': version};
        while (reader.offset < data.length) {
          final key = reader.ase();
          if (key.isEmpty) break;
          rules[key] = reader.ase();
        }
        return ServerStatus(
          name,
          players,
          capacity,
          ping,
          mode,
          rules['language'] ?? 'Unavailable',
          password,
          rules,
        );
      }
      List<int> header(int opcode) => [
        83,
        65,
        77,
        80,
        ...ip.rawAddress,
        server.port & 255,
        server.port >> 8,
        opcode,
      ];
      Future<(Uint8List, int)> request(int opcode) {
        final packet = header(opcode);
        return _send(
          ip,
          server.port,
          packet,
          (bytes) =>
              bytes.length > packet.length &&
              List.generate(
                packet.length,
                (i) => bytes[i] == packet[i],
              ).every((match) => match),
        );
      }

      final (data, ping) = await request(105);
      final reader = _Packet(data, 11);
      final password = reader.uint(1) != 0;
      final players = reader.uint(2);
      final capacity = reader.uint(2);
      final name = reader.samp(4);
      final mode = reader.samp(4);
      final language = reader.samp(4);
      final rules = <String, String>{};
      if (includeRules) {
        try {
          final (bytes, _) = await request(114);
          final response = _Packet(bytes, 11);
          final count = response.uint(2);
          for (var i = 0; i < count; i++) {
            rules[response.samp(1)] = response.samp(1);
          }
        } catch (_) {
          // Some servers disable rules queries.
        }
      }
      return ServerStatus(
        name,
        players,
        capacity,
        ping,
        mode,
        language,
        password,
        rules,
      );
    } catch (_) {
      return null;
    }
  }

  Future<(Uint8List, int)> _send(
    InternetAddress ip,
    int port,
    List<int> packet,
    bool Function(Uint8List) matches,
  ) async {
    final socket = await RawDatagramSocket.bind(InternetAddress.anyIPv4, 0);
    final result = Completer<(Uint8List, int)>();
    final watch = Stopwatch()..start();
    final subscription = socket.listen(
      (event) {
        if (event != RawSocketEvent.read || result.isCompleted) return;
        final reply = socket.receive();
        if (reply != null &&
            reply.address == ip &&
            reply.port == port &&
            matches(reply.data)) {
          result.complete((reply.data, watch.elapsedMilliseconds));
        }
      },
      onError: (Object error) {
        if (!result.isCompleted) result.completeError(error);
      },
    );
    try {
      socket.send(packet, ip, port);
      return await result.future.timeout(const Duration(seconds: 2));
    } finally {
      await subscription.cancel();
      socket.close();
    }
  }
}

class _Packet {
  _Packet(this.data, this.offset);
  final Uint8List data;
  int offset;
  int uint(int size) {
    var value = 0;
    for (var i = 0; i < size; i++) {
      value |= data[offset++] << (8 * i);
    }
    return value;
  }

  String read(int count) {
    final bytes = data.sublist(offset, offset + count);
    offset += count;
    try {
      return utf8.decode(bytes);
    } on FormatException {
      return latin1.decode(bytes);
    }
  }

  String ase() {
    final count = uint(1);
    return count == 0 ? '' : read(count - 1);
  }

  String samp(int size) => read(uint(size));
}
