import 'dart:convert';

import 'package:shared_preferences/shared_preferences.dart';

enum Engine {
  samp,
  mta;

  String get label => this == samp ? 'SA-MP' : 'MTA';
}

class Server {
  const Server(this.name, this.host, this.port, this.engine);
  final String name, host;
  final int port;
  final Engine engine;
  String get address => '$host:$port';
  String get id => '${engine.name}:$address';
  Map<String, Object> toJson() => {
    'name': name,
    'host': host,
    'port': port,
    'engine': engine.name,
  };
  factory Server.fromJson(Map<String, dynamic> j) => Server(
    j['name'] as String,
    j['host'] as String,
    j['port'] as int,
    Engine.values.byName(j['engine'] as String),
  );
}

const featured = [
  Server('WTLS 2', '176.31.198.245', 7777, Engine.samp),
  Server('CODE5: Los Santos', '95.111.255.158', 7777, Engine.samp),
  Server('GamerX', '178.32.60.120', 8800, Engine.samp),
  Server('CIT', '94.23.158.180', 22003, Engine.mta),
  Server('Mr. Green Racing', 'race.mrgreengaming.com', 22003, Engine.mta),
  Server('FFS Gaming', '141.94.98.6', 22003, Engine.mta),
];

class ConfigService {
  ConfigService(this.preferences);
  final SharedPreferences preferences;
  Map<String, dynamic> data = {};
  void load() {
    try {
      data = (jsonDecode(preferences.getString('aura.config') ?? '{}') as Map)
          .cast<String, dynamic>();
      servers;
    } catch (_) {
      data = {};
    }
  }

  bool enabled(String key) => data[key] == true;

  String string(String key, [String fallback = '']) =>
      data[key] is String ? data[key] as String : fallback;
  List<String> strings(String key) =>
      (data[key] is List ? data[key] as List : const [])
          .whereType<String>()
          .toList();
  List<Server> get servers => [
    ...featured,
    ...((data['servers'] as List?) ?? []).map(
      (j) => Server.fromJson((j as Map).cast<String, dynamic>()),
    ),
  ];
  Future<void> set(String key, Object value) async {
    data[key] = value;
    await preferences.setString('aura.config', jsonEncode(data));
  }

  Future<void> reset() async {
    data = {};
    await preferences.remove('aura.config');
  }
}
