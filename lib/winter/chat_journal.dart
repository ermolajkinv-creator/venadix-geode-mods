import 'package:flutter/material.dart';

class JournalEntry {
  const JournalEntry(this.text, this.deleted, this.time, this.previous);
  final String text;
  final bool deleted;
  final int time;
  final List<String> previous;
}

enum JournalFilter { all, edited, deleted }

class ChatJournal extends StatefulWidget {
  const ChatJournal({super.key, required this.entries, required this.room});
  final List<JournalEntry> entries;
  final String room;
  @override
  State<ChatJournal> createState() => _ChatJournalState();
}

class _ChatJournalState extends State<ChatJournal> {
  JournalFilter filter = JournalFilter.all;
  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    final entries =
        widget.entries
            .where(
              (e) => switch (filter) {
                JournalFilter.all => true,
                JournalFilter.edited => e.previous.isNotEmpty,
                JournalFilter.deleted => e.deleted,
              },
            )
            .toList()
          ..sort((a, b) => b.time.compareTo(a.time));
    return Scaffold(
      appBar: AppBar(title: const Text('Журнал чата')),
      body: SafeArea(
        top: false,
        child: ListView(
          padding: const EdgeInsets.fromLTRB(16, 8, 16, 32),
          children: [
            Text(widget.room, style: theme.textTheme.titleMedium),
            const SizedBox(height: 12),
            Wrap(
              spacing: 6,
              runSpacing: 4,
              children: [
                for (final (key, label) in const [
                  (JournalFilter.all, 'Все'),
                  (JournalFilter.edited, 'Правки'),
                  (JournalFilter.deleted, 'Удаления'),
                ])
                  ChoiceChip(
                    label: Text(label),
                    selected: key == filter,
                    onSelected: (_) => setState(() => filter = key),
                  ),
              ],
            ),
            const SizedBox(height: 16),
            if (entries.isEmpty)
              const Padding(
                padding: EdgeInsets.symmetric(vertical: 30),
                child: Center(child: Text('Сохранённых событий нет')),
              ),
            for (final item in entries)
              Card(
                child: Padding(
                  padding: const EdgeInsets.all(14),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        item.deleted ? 'Удалено' : 'Изменено',
                        style: theme.textTheme.labelLarge?.copyWith(
                          color: item.deleted
                              ? theme.colorScheme.error
                              : theme.colorScheme.primary,
                        ),
                      ),
                      const SizedBox(height: 6),
                      SelectableText(item.text),
                      for (final text in item.previous.reversed)
                        Padding(
                          padding: const EdgeInsets.only(top: 8),
                          child: Text(
                            'Раньше · $text',
                            style: theme.textTheme.bodySmall,
                          ),
                        ),
                    ],
                  ),
                ),
              ),
          ],
        ),
      ),
    );
  }
}
