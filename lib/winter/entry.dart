import 'package:flutter/material.dart';
import 'demo_store.dart';
import 'screens.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final store = await DemoStore.load();
  runApp(WinterChatApp(store: store));
}

class WinterChatApp extends StatelessWidget {
  const WinterChatApp({super.key, required this.store, this.onOpenKomet});
  final DemoStore store;
  final VoidCallback? onOpenKomet;

  ThemeData theme(Brightness brightness) {
    final scheme = ColorScheme.fromSeed(
      seedColor: const Color(0xff465d9e),
      brightness: brightness,
    );
    return ThemeData(
      useMaterial3: true,
      colorScheme: scheme,
      scaffoldBackgroundColor: scheme.surface,
      inputDecorationTheme: const InputDecorationTheme(
        border: OutlineInputBorder(),
      ),
    );
  }

  @override
  Widget build(BuildContext context) => MaterialApp(
    title: 'Winter Chat',
    debugShowCheckedModeBanner: false,
    theme: theme(Brightness.light),
    darkTheme: theme(Brightness.dark),
    home: DemoInbox(store: store, onOpenKomet: onOpenKomet),
  );
}
