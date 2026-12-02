import 'dart:async';
import 'dart:io';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:package_info_plus/package_info_plus.dart';
import '../../../core/protocol/packet.dart';
import '../../widgets/custom_notification.dart';
import '../../widgets/update_dialog.dart' show openWinterReleases;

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

typedef CodeRequestFailure = ({String summary, bool requiresUpdate});

CodeRequestFailure describeCodeRequestFailure(Object error) {
  if (error is! PacketError) {
    final result = switch (error) {
      TimeoutException() => 'timeout',
      SocketException() || HandshakeException() => 'connection_error',
      _ => 'unclassified_error',
    };
    return (summary: 'result=$result', requiresUpdate: false);
  }
  final text = error.message.toLowerCase();
  final mentionsUpdate =
      text.contains('устарел') ||
      text.contains('обновите приложение') ||
      text.contains('обновитесь') ||
      text.contains('outdated') ||
      text.contains('please update');
  return (
    summary: [
      'result=server_error',
      'server_code=${_publicErrorCode(error.errorKey) ?? 'unavailable'}',
      'update_wording=${mentionsUpdate ? 'yes' : 'no'}',
      'retry_requested=${(error.retryAfterSeconds ?? 0) > 0 ? 'yes' : 'no'}',
    ].join('\n'),
    requiresUpdate: error.errorKey == 'client.unsupported-version',
  );
}

class CodeRequestDetails extends StatelessWidget {
  const CodeRequestDetails({super.key, required this.failure});
  final CodeRequestFailure failure;

  Future<void> _open(BuildContext context) async {
    final ru = Localizations.localeOf(context).languageCode == 'ru';
    String version = 'unknown';
    try {
      final info = await PackageInfo.fromPlatform();
      version = '${info.version} (${info.buildNumber})';
    } on PlatformException {
    } on MissingPluginException {}
    if (!context.mounted) return;
    final report = 'Winter MAX $version\nstep=request_code\n${failure.summary}';
    final copy = await Navigator.of(context, rootNavigator: true).push<bool>(
      PageRouteBuilder<bool>(
        transitionDuration: Duration.zero,
        reverseTransitionDuration: Duration.zero,
        pageBuilder: (page, _, __) => Scaffold(
          body: SafeArea(
            child: AlertDialog(
              title: Text(ru ? 'Запрос кода' : 'Code request'),
              content: SingleChildScrollView(child: SelectableText(report)),
              actions: [
                TextButton(
                  onPressed: () => Navigator.pop(page, false),
                  child: Text(ru ? 'Закрыть' : 'Close'),
                ),
                FilledButton(
                  onPressed: () => Navigator.pop(page, true),
                  child: Text(ru ? 'Скопировать' : 'Copy'),
                ),
              ],
            ),
          ),
        ),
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
  Widget build(BuildContext context) {
    final ru = Localizations.localeOf(context).languageCode == 'ru';
    final details = TextButton(
      onPressed: () => _open(context),
      child: Text(ru ? 'Подробности ошибки' : 'Error details'),
    );
    if (!failure.requiresUpdate) return details;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Semantics(
          liveRegion: true,
          child: Text(
            ru
                ? 'MAX отклонил запрос кода для этой версии Winter MAX.'
                : 'MAX declined the code request for this version of Winter MAX.',
            style: Theme.of(context).textTheme.bodyMedium,
          ),
        ),
        const SizedBox(height: 8),
        Wrap(
          spacing: 8,
          children: [
            FilledButton.tonal(
              onPressed: () => openWinterReleases(context),
              child: Text(ru ? 'Обновления на GitHub' : 'Updates on GitHub'),
            ),
            details,
          ],
        ),
      ],
    );
  }
}
