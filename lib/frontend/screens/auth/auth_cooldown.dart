import '../../../core/protocol/packet.dart';

class AuthCooldown {
  DateTime? _until;

  int remainingAt(DateTime now) {
    final ms = _until?.difference(now).inMilliseconds ?? 0;
    return ms <= 0 ? 0 : (ms + 999) ~/ 1000;
  }

  void observe(Object error, DateTime now) {
    final seconds = error is PacketError ? error.retryAfterSeconds : null;
    if (seconds == null || seconds <= remainingAt(now)) return;
    final limit = DateTime.utc(9999, 12, 31);
    _until = seconds > limit.difference(now).inSeconds
        ? limit
        : now.add(Duration(seconds: seconds));
  }
}
