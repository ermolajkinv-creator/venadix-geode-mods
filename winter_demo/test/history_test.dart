import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:winterchat/winter/demo_store.dart';
import 'package:winterchat/winter/entry.dart';
import 'package:flutter/material.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));
  test('retention is opt-in, per room, persistent, and erasable', () async {
    final store = await DemoStore.load();
    final a = store.rooms.first, b = store.rooms.last;
    await store.remember(a, true);
    final m = a.messages.first;
    await store.edit(a, m, 'правка');
    await store.edit(a, m, 'правка');
    expect(m.history, hasLength(1));
    expect(m.history.single['text'], 'Встретимся у катка в семь?');
    await store.remove(a, m);
    await store.send(b, 'другое');
    await store.remove(b, b.messages.single);
    expect(b.messages, isEmpty);
    final restored = await DemoStore.load();
    expect(restored.rooms.first.messages.single.deleted, isTrue);
    expect(restored.rooms.last.remember, isFalse);
    await restored.remember(restored.rooms.first, false);
    expect((await DemoStore.load()).rooms.first.messages, isEmpty);
  });
  testWidgets('a user can send, edit, inspect the previous text and delete', (
    tester,
  ) async {
    final store = await DemoStore.load();
    await tester.pumpWidget(WinterChatApp(store: store));
    await tester.tap(find.text('Метель'));
    await tester.pumpAndSettle();
    await tester.tap(find.byTooltip('Настройки чата'));
    await tester.pumpAndSettle();
    await tester.tap(find.byType(SwitchListTile));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField), 'До правки');
    await tester.tap(find.byTooltip('Отправить'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('До правки'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Изменить'));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextFormField), 'После правки');
    await tester.tap(find.text('Сохранить'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('После правки'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('История правок'));
    await tester.pumpAndSettle();
    expect(find.text('До правки'), findsOneWidget);
    Navigator.of(tester.element(find.text('История правок'))).pop();
    await tester.pumpAndSettle();
    await tester.tap(find.text('После правки'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Удалить сообщение'));
    await tester.pumpAndSettle();
    expect(find.text('Удалено'), findsOneWidget);
    await tester.tap(find.byTooltip('Журнал чата'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Удаления'));
    await tester.pumpAndSettle();
    expect(find.text('Раньше · До правки'), findsOneWidget);
  });
}
