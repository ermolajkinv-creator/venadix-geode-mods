import 'dart:async';
import 'package:flutter/services.dart';
import 'package:package_info_plus/package_info_plus.dart';
import 'package:komet/frontend/screens/auth/code_request_details.dart';
import 'package:flutter/material.dart';
import 'package:komet/main.dart' as app show api;
import 'package:komet/frontend/screens/auth/code_confirmation_screen.dart';
import 'package:komet/frontend/screens/auth/session_stale_recovery.dart';
import 'package:komet/l10n/app_localizations.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:url_launcher_platform_interface/link.dart' show LinkDelegate;
import 'package:url_launcher_platform_interface/url_launcher_platform_interface.dart';
import 'package:komet/backend/api.dart';
import 'package:komet/backend/modules/account.dart';
import 'package:komet/core/protocol/opcode_map.dart';
import 'package:komet/core/protocol/packet.dart';
import 'package:komet/core/transport/tls_config.dart';
import 'package:komet/frontend/screens/auth/auth_cooldown.dart';
import 'package:shared_preferences/shared_preferences.dart';

class RecordingUrlLauncher extends UrlLauncherPlatform {
  String? opened;
  PreferredLaunchMode? mode;
  @override
  LinkDelegate? get linkDelegate => null;
  @override
  Future<bool> launchUrl(String url, LaunchOptions options) async {
    opened = url;
    mode = options.mode;
    return true;
  }
}

class StubApi extends Fake implements Api {
  StubApi(this.response);
  final Packet response;
  int requests = 0;
  @override
  int? get callsSeed => null;
  @override
  String? get deviceId => null;
  @override
  SessionState get state => SessionState.online;
  @override
  Stream<SessionState> get stateStream => const Stream.empty();
  @override
  Future<Packet> sendRequest(
    int opcode,
    Map<dynamic, dynamic> payload, {
    bool silent = false,
  }) async {
    requests++;
    return response;
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  testWidgets('a dropped login session waits for an explicit resend', (
    tester,
  ) async {
    await tester.pumpWidget(
      const MaterialApp(
        localizationsDelegates: AppLocalizations.localizationsDelegates,
        supportedLocales: AppLocalizations.supportedLocales,
        home: CodeConfirmationScreen(
          phoneNumber: 'test',
          rawPhone: '',
          token: 'test',
        ),
      ),
    );
    final state =
        tester.state(find.byType(CodeConfirmationScreen))
            as SessionStaleRecovery;
    state.recoverStaleSession();
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 350));
    expect(
      find.text('Сессия входа завершилась. Запросите новый код вручную.'),
      findsOneWidget,
    );
    expect(state.recovering, isFalse);
    state.recoverStaleSession();
    expect(state.recovering, isFalse);
    await tester.pumpWidget(const SizedBox.shrink());
    await app.api.dispose();
    await tester.pump(const Duration(seconds: 1));
  });

  test(
    'code request preserves a server update rejection in both reply formats',
    () async {
      for (final cmd in [CmdType.ok, CmdType.error]) {
        final api = StubApi(
          Packet(
            opcode: Opcode.authRequest,
            cmd: cmd,
            payload: {
              'error': 'client.unsupported-version',
              'localizedMessage': 'Приложение устарело, пожалуйста обновитесь',
              'token': 'fixture-only',
            },
          ),
        );
        final account = AccountModule(api);
        await expectLater(
          account.requestCode('000000'),
          throwsA(
            isA<PacketError>().having(
              (e) => describeCodeRequestFailure(e).summary,
              'report',
              'result=server_error\nserver_code=client.unsupported-version\nupdate_wording=yes\nretry_requested=no',
            ),
          ),
        );
        expect(api.requests, 1);
        expect(account.isLoggedIn, isFalse);
      }
    },
  );

  test(
    'an accepted code request returns the challenge without starting a session',
    () async {
      final api = StubApi(
        Packet(
          cmd: CmdType.ok,
          opcode: Opcode.authRequest,
          payload: {'token': 'fixture-only'},
        ),
      );
      final account = AccountModule(api);
      final result = await account.requestCode('000000');
      expect(result.token, 'fixture-only');
      expect(account.isLoggedIn, isFalse);
      expect(api.requests, 1);
    },
  );

  test(
    'unrecognized server data and local exception contents stay out of reports',
    () {
      final report = describeCodeRequestFailure(
        const PacketError(
          'fixture-private-text',
          errorKey: 'fixture-private-000000',
          retryAfterSeconds: 30,
        ),
      );
      expect(
        report.summary,
        'result=server_error\nserver_code=unavailable\nupdate_wording=no\nretry_requested=yes',
      );
      expect(
        describeCodeRequestFailure(
          TimeoutException('fixture-private-text'),
        ).summary,
        'result=timeout',
      );
      expect(
        describeCodeRequestFailure(StateError('fixture-private-text')).summary,
        'result=unclassified_error',
      );
    },
  );

  testWidgets('failure details preview exactly what is copied on demand', (
    tester,
  ) async {
    PackageInfo.setMockInitialValues(
      appName: 'Client',
      packageName: 'test.app',
      version: '0.2.1',
      buildNumber: '2003',
      buildSignature: '',
    );
    String? copied;
    final messenger = tester.binding.defaultBinaryMessenger;
    messenger.setMockMethodCallHandler(SystemChannels.platform, (call) async {
      if (call.method == 'Clipboard.setData')
        copied = call.arguments['text'] as String;
      return null;
    });
    addTearDown(
      () => messenger.setMockMethodCallHandler(SystemChannels.platform, null),
    );
    const summary =
        'result=server_error\nserver_code=unavailable\nupdate_wording=yes\nretry_requested=no';
    const preview = 'Winter MAX 0.2.1 (2003)\nstep=request_code\n$summary';
    await tester.pumpWidget(
      const MaterialApp(
        home: Scaffold(
          body: Column(
            children: [
              Text('fixture phone field'),
              CodeRequestDetails(
                failure: (summary: summary, requiresUpdate: false),
              ),
            ],
          ),
        ),
      ),
    );
    await tester.tap(find.text('Error details'));
    await tester.pumpAndSettle();
    expect(find.text(preview), findsOneWidget);
    expect(find.text('fixture phone field'), findsNothing);
    await tester.tap(find.text('Close'));
    await tester.pumpAndSettle();
    expect(copied, isNull);
    expect(find.text('fixture phone field'), findsOneWidget);
    await tester.tap(find.text('Error details'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Copy'));
    await tester.pumpAndSettle();
    expect(copied, preview);
    await tester.pump(const Duration(seconds: 4));
    await tester.pumpAndSettle();
  });

  testWidgets(
    'only a structured unsupported version offers the Winter release page',
    (tester) async {
      final original = UrlLauncherPlatform.instance;
      final launcher = RecordingUrlLauncher();
      UrlLauncherPlatform.instance = launcher;
      addTearDown(() => UrlLauncherPlatform.instance = original);
      Future<void> show(Object error) => tester.pumpWidget(
        MaterialApp(
          localizationsDelegates: AppLocalizations.localizationsDelegates,
          supportedLocales: AppLocalizations.supportedLocales,
          home: Scaffold(
            body: CodeRequestDetails(
              failure: describeCodeRequestFailure(error),
            ),
          ),
        ),
      );
      await show(const PacketError('Please update'));
      expect(find.text('Updates on GitHub'), findsNothing);
      await show(
        const PacketError(
          'Test response',
          errorKey: 'client.unsupported-version',
        ),
      );
      await tester.pump(const Duration(seconds: 8));
      expect(
        find.text(
          'MAX declined the code request for this version of Winter MAX.',
        ),
        findsOneWidget,
      );
      expect(launcher.opened, isNull);
      await tester.tap(find.text('Updates on GitHub'));
      await tester.pumpAndSettle();
      expect(launcher.mode, PreferredLaunchMode.externalApplication);
      expect(
        launcher.opened,
        'https://github.com/ermolajkinv-creator/venadix-geode-mods/releases?q=winter-max',
      );
    },
  );

  test('wrong second factor keeps the challenge open', () {
    final response = Packet(
      opcode: Opcode.authLoginCheckPassword,
      cmd: CmdType.error,
      payload: {'message': 'FAIL_WRONG_PASSWORD'},
    );
    expect(
      () => throwIfPacketError(response),
      throwsA(isA<IncorrectSecondFactor>()),
    );
    expect(isSessionStateError(packetErrorFor(response)), isFalse);
  });
  test('an expired session still requires signing in again', () {
    final error = packetErrorFor(
      Packet(cmd: CmdType.error, payload: {'message': 'FAIL_LOGIN_TOKEN'}),
    );
    expect(error, isA<SessionExpiredException>());
  });
  test(
    'a server refusal is returned without creating another request',
    () async {
      final api = StubApi(
        Packet(
          cmd: CmdType.error,
          payload: {'localizedMessage': 'Вход отклонён'},
        ),
      );
      await expectLater(
        AccountModule(api).verifyCode('000000', 'test'),
        throwsA(isA<PacketError>()),
      );
      expect(api.requests, 1);
    },
  );
  test('a second-factor challenge never activates a session', () async {
    final api = StubApi(
      Packet(
        cmd: CmdType.ok,
        payload: {
          'passwordChallenge': {'trackId': 'test'},
          'accountId': 7,
          'tokenAttrs': {
            'LOGIN': {'token': 'fixture-only'},
          },
        },
      ),
    );
    final account = AccountModule(api);
    expect(
      (await account.verifyCode('000000', 'test')).requiresPassword,
      isTrue,
    );
    expect(account.isLoggedIn, isFalse);
    expect(api.requests, 1);
  });
  test(
    'an embedded rejection and its wait take precedence over other fields',
    () async {
      final api = StubApi(
        Packet(
          cmd: CmdType.ok,
          payload: {
            'error': 'limited',
            'localizedMessage': 'Подождите',
            'retryAfterSeconds': 80,
            'accountId': 7,
            'tokenAttrs': {
              'LOGIN': {'token': 'fixture-only'},
            },
          },
        ),
      );
      final account = AccountModule(api);
      await expectLater(
        account.verifyCode('000000', 'test'),
        throwsA(
          isA<PacketError>().having(
            (e) => e.retryAfterSeconds,
            'server wait',
            80,
          ),
        ),
      );
      expect(account.isLoggedIn, isFalse);
      expect(api.requests, 1);
    },
  );

  test('an incomplete verification response fails closed', () async {
    final api = StubApi(Packet(cmd: CmdType.ok, payload: {}));
    await expectLater(
      AccountModule(api).verifyCode('000000', 'test'),
      throwsA(isA<PacketError>()),
    );
    expect(api.requests, 1);
  });
  test('explicit server wait is respected and cannot be shortened', () {
    final now = DateTime.utc(2025);
    final limit = AuthCooldown();
    final error = packetErrorFor(
      Packet(cmd: CmdType.error, payload: {'retryAfterSeconds': '90'}),
    );
    limit.observe(error, now);
    limit.observe(const PacketError('pause', retryAfterSeconds: 5), now);
    expect(limit.remainingAt(now.add(const Duration(milliseconds: 89500))), 1);
    expect(limit.remainingAt(now.add(const Duration(seconds: 90))), 0);
    limit.observe(const PacketError('other'), now);
    expect(limit.remainingAt(now), 90);
  });
  test(
    'Winter flavor enforces certificate verification despite an old debug preference',
    () async {
      SharedPreferences.setMockInitialValues({TlsConfig.prefKey: true});
      expect(await TlsConfig.isInsecureAllowed(), isFalse);
      await TlsConfig.setInsecureAllowed(true);
      expect(
        (await SharedPreferences.getInstance()).getBool(TlsConfig.prefKey),
        isFalse,
      );
    },
  );
}
