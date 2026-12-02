import 'package:flutter/material.dart';
import 'package:komet/main.dart' as app show api;
import 'package:komet/frontend/screens/auth/code_confirmation_screen.dart';
import 'package:komet/frontend/screens/auth/session_stale_recovery.dart';
import 'package:komet/l10n/app_localizations.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:komet/backend/api.dart';
import 'package:komet/backend/modules/account.dart';
import 'package:komet/core/protocol/opcode_map.dart';
import 'package:komet/core/protocol/packet.dart';
import 'package:komet/core/transport/tls_config.dart';
import 'package:komet/frontend/screens/auth/auth_cooldown.dart';
import 'package:shared_preferences/shared_preferences.dart';

class StubApi extends Fake implements Api {
  StubApi(this.response);
  final Packet response;
  int requests = 0;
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
