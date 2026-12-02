import 'dart:async';
import 'dart:io';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:package_info_plus/package_info_plus.dart';
import '../../../core/protocol/packet.dart';
import '../../widgets/custom_notification.dart';

String? _publicErrorCode(String? key) {
  if (key == null || key.isEmpty || key.length > 64) return null;
  const words = {
    'access',
    'account',
    'app',
    'application',
    'auth',
    'authentication',
    'bad',
    'blocked',
    'client',
    'code',
    'deprecated',
    'denied',
    'device',
    'error',
    'expired',
    'fail',
    'failed',
    'flood',
    'forbidden',
    'incompatible',
    'invalid',
    'limit',
    'limited',
    'many',
    'method',
    'not',
    'old',
    'outdated',
    'phone',
    'rate',
    'request',
    'requests',
    'required',
    'restricted',
    'retry',
    'session',
    'sms',
    'supported',
    'timeout',
    'too',
    'unavailable',
    'unknown',
    'unsupported',
    'update',
    'upgrade',
    'validation',
    'version',
    'wait',
    'wrong',
  };
  final parts = key.toLowerCase().split(RegExp(r'[._-]'));
  return parts.every(words.contains) ? key : null;
}

String codeRequestSummary(Object error) {
  if (error is TimeoutException) return 'result=timeout';
  if (error is SocketException || error is HandshakeException) {
    return 'result=connection_error';
  }
  if (error is! PacketError) return 'result=unclassified_error';
  final text = error.message.toLowerCase();
  final mentionsUpdate =
      text.contains('устарел') ||
      text.contains('обновите приложение') ||
      text.contains('обновитесь') ||
      text.contains('outdated') ||
      text.contains('please update');
  return [
    'result=server_error',
    'server_code=${_publicErrorCode(error.errorKey) ?? 'unavailable'}',
    'update_wording=${mentionsUpdate ? 'yes' : 'no'}',
    'retry_requested=${(error.retryAfterSeconds ?? 0) > 0 ? 'yes' : 'no'}',
  ].join('\n');
}

class CodeRequestDetails extends StatelessWidget {
  const CodeRequestDetails({super.key, required this.summary});
  final String summary;

  Future<void> _open(BuildContext context) async {
    final ru = Localizations.localeOf(context).languageCode == 'ru';
    String version = 'unknown';
    try {
      final info = await PackageInfo.fromPlatform();
      version = '${info.version} (${info.buildNumber})';
    } on PlatformException {
    } on MissingPluginException {}
    if (!context.mounted) return;
    final report = 'Winter MAX $version\nstep=request_code\n$summary';
    final copy = await showDialog<bool>(
      context: context,
      builder: (dialog) => AlertDialog(
        title: Text(ru ? 'Запрос кода' : 'Code request'),
        content: SingleChildScrollView(child: SelectableText(report)),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(dialog, false),
            child: Text(ru ? 'Закрыть' : 'Close'),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(dialog, true),
            child: Text(ru ? 'Скопировать' : 'Copy'),
          ),
        ],
      ),
    );
    if (copy != true || !context.mounted) return;
    try {
      await Clipboard.setData(ClipboardData(text: report));
      if (context.mounted) {
        showCustomNotification(
          context,
          ru ? 'Отчёт скопирован' : 'Report copied',
        );
      }
    } on PlatformException {
      if (context.mounted) {
        showCustomNotification(
          context,
          ru ? 'Не удалось скопировать' : 'Could not copy',
        );
      }
    }
  }

  @override
  Widget build(BuildContext context) => TextButton(
    onPressed: () => _open(context),
    child: Text(
      Localizations.localeOf(context).languageCode == 'ru'
          ? 'Подробности ошибки'
          : 'Error details',
    ),
  );
}
