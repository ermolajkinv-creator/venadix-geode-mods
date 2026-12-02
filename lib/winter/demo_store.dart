import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../core/storage/message_revisions.dart';

class DemoMessage {
  DemoMessage(
    this.text,
    this.mine,
    this.sent, {
    this.deleted = false,
    this.edited = false,
    List<Map<String, dynamic>>? history,
  }) : history = history ?? [];

  String text;
  final bool mine;
  final int sent;
  bool deleted, edited;
  List<Map<String, dynamic>> history;

  Map<String, dynamic> encode() => {
    'text': text,
    'mine': mine,
    'sent': sent,
    'deleted': deleted,
    'edited': edited,
    'history': history,
  };
  factory DemoMessage.decode(Map<String, dynamic> j) => DemoMessage(
    j['text'] as String,
    j['mine'] as bool,
    j['sent'] as int,
    deleted: j['deleted'] as bool,
    edited: j['edited'] as bool,
    history: (j['history'] as List)
        .map((e) => Map<String, dynamic>.from(e as Map))
        .toList(),
  );
}

class DemoRoom {
  DemoRoom(this.name, this.messages);
  final String name;
  List<DemoMessage> messages;
  bool remember = false;
  Map<String, dynamic> encode() => {
    'remember': remember,
    'messages': messages.map((e) => e.encode()).toList(),
  };
}

class DemoStore extends ChangeNotifier {
  DemoStore._(this._prefs, this.rooms);
  final SharedPreferences _prefs;
  final List<DemoRoom> rooms;
  static const _key = 'winter_offline_demo_v1';
  Future<void> _writes = Future.value();

  static Future<DemoStore> load() async {
    final prefs = await SharedPreferences.getInstance();
    final now = DateTime.now().millisecondsSinceEpoch;
    final rooms = [
      DemoRoom('Метель', [
        DemoMessage('Встретимся у катка в семь?', false, now),
      ]),
      DemoRoom('Черновики', []),
    ];
    final data = prefs.getString(_key);
    if (data != null) {
      final stored = jsonDecode(data) as Map<String, dynamic>;
      for (final room in rooms) {
        final row = stored[room.name] as Map<String, dynamic>?;
        if (row == null) continue;
        room.remember = row['remember'] == true;
        room.messages = (row['messages'] as List)
            .map((e) => DemoMessage.decode(e as Map<String, dynamic>))
            .toList();
      }
    }
    return DemoStore._(prefs, rooms);
  }

  Future<void> _save() {
    final snapshot = jsonEncode({
      for (final room in rooms) room.name: room.encode(),
    });
    _writes = _writes.catchError((Object _) {}).then((_) async {
      if (!await _prefs.setString(_key, snapshot))
        throw StateError('Не удалось сохранить переписку на устройстве');
    });
    notifyListeners();
    return _writes;
  }

  Future<void> remember(DemoRoom room, bool value) {
    room.remember = value;
    if (!value) {
      room.messages.removeWhere((m) => m.deleted);
      for (final m in room.messages) {
        m.history.clear();
      }
    }
    return _save();
  }

  Future<void> send(DemoRoom room, String text, {bool mine = true}) {
    if (text.trim().isEmpty) return Future.value();
    room.messages.add(
      DemoMessage(text.trim(), mine, DateTime.now().millisecondsSinceEpoch),
    );
    return _save();
  }

  Future<void> edit(DemoRoom room, DemoMessage message, String next) {
    next = next.trim();
    if (message.deleted || next.isEmpty || message.text == next)
      return Future.value();
    if (room.remember) {
      message.history = appendMessageRevision(
        message.history,
        message.text,
        DateTime.now().millisecondsSinceEpoch,
      );
    }
    message.text = next;
    message.edited = true;
    return _save();
  }

  Future<void> remove(DemoRoom room, DemoMessage message) {
    if (room.remember) {
      message.deleted = true;
    } else {
      room.messages.remove(message);
    }
    return _save();
  }
}
