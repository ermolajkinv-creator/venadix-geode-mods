import 'chat_journal.dart';
import 'package:flutter/material.dart';
import '../frontend/widgets/springy_tap.dart';
import 'demo_store.dart';

String clock(int timestamp) {
  final date = DateTime.fromMillisecondsSinceEpoch(timestamp);
  return '${date.hour.toString().padLeft(2, '0')}:${date.minute.toString().padLeft(2, '0')}';
}

class RoomIcon extends StatelessWidget {
  const RoomIcon({super.key, required this.notes, this.size = 46});
  final bool notes;
  final double size;
  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    return Container(
      width: size,
      height: size,
      alignment: Alignment.center,
      decoration: BoxDecoration(
        color: notes ? s.tertiaryContainer : s.primaryContainer,
        borderRadius: BorderRadius.circular(size * .36),
      ),
      child: Icon(
        notes ? Icons.bookmark_outline : Icons.ac_unit_rounded,
        size: size * .5,
        color: notes ? s.onTertiaryContainer : s.onPrimaryContainer,
      ),
    );
  }
}

class DemoInbox extends StatelessWidget {
  const DemoInbox({super.key, required this.store, this.onOpenKomet});
  final DemoStore store;
  final VoidCallback? onOpenKomet;

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    final s = theme.colorScheme;
    return Scaffold(
      body: SafeArea(
        child: ListenableBuilder(
          listenable: store,
          builder: (context, _) => ListView(
            padding: const EdgeInsets.fromLTRB(20, 28, 20, 24),
            children: [
              Row(
                children: [
                  Icon(Icons.ac_unit, color: s.primary),
                  const SizedBox(width: 8),
                  Text('Winter Chat', style: theme.textTheme.titleMedium),
                  const Spacer(),
                  const Icon(Icons.wifi_off_rounded, size: 16),
                  const SizedBox(width: 6),
                  const Text('Демо'),
                ],
              ),
              const SizedBox(height: 32),
              Text(
                'Чаты',
                style: theme.textTheme.displayMedium?.copyWith(
                  fontWeight: FontWeight.w700,
                  letterSpacing: -1,
                ),
              ),
              const SizedBox(height: 8),
              Text(
                'Сообщения в этих чатах хранятся на устройстве.',
                style: theme.textTheme.bodyMedium?.copyWith(
                  color: s.onSurfaceVariant,
                ),
              ),
              const SizedBox(height: 24),
              for (final room in store.rooms)
                Padding(
                  padding: const EdgeInsets.only(bottom: 8),
                  child: SpringyTap(
                    enabled: !MediaQuery.disableAnimationsOf(context),
                    child: Material(
                      color: s.surfaceContainerLow,
                      borderRadius: BorderRadius.circular(22),
                      child: ListTile(
                        shape: RoundedRectangleBorder(
                          borderRadius: BorderRadius.circular(22),
                        ),
                        contentPadding: const EdgeInsets.symmetric(
                          horizontal: 14,
                          vertical: 8,
                        ),
                        leading: RoomIcon(notes: room == store.rooms.last),
                        title: Text(room.name),
                        subtitle: Text(
                          room.messages.isEmpty
                              ? 'Пока нет сообщений'
                              : room.messages.last.deleted
                              ? 'Сообщение удалено'
                              : room.messages.last.text,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                        ),
                        trailing: const Icon(Icons.chevron_right_rounded),
                        onTap: () => Navigator.push(
                          context,
                          MaterialPageRoute<void>(
                            builder: (_) => DemoChat(store: store, room: room),
                          ),
                        ),
                      ),
                    ),
                  ),
                ),
              if (onOpenKomet != null)
                Padding(
                  padding: const EdgeInsets.only(top: 18),
                  child: OutlinedButton.icon(
                    onPressed: onOpenKomet,
                    icon: const Icon(Icons.public),
                    label: const Text('Открыть онлайн-клиент Komet'),
                  ),
                ),
            ],
          ),
        ),
      ),
    );
  }
}

class DemoChat extends StatefulWidget {
  const DemoChat({super.key, required this.store, required this.room});
  final DemoStore store;
  final DemoRoom room;
  @override
  State<DemoChat> createState() => _DemoChatState();
}

class _DemoChatState extends State<DemoChat> {
  final input = TextEditingController();
  final scroll = ScrollController();
  DemoRoom get room => widget.room;

  @override
  void dispose() {
    input.dispose();
    scroll.dispose();
    super.dispose();
  }

  Future<void> send({bool incoming = false}) async {
    final text = incoming ? 'Это входящее сообщение для проверки.' : input.text;
    if (text.trim().isEmpty) return;
    if (!incoming) input.clear();
    await widget.store.send(room, text, mine: !incoming);
    if (!mounted) return;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted || !scroll.hasClients) return;
      scroll.jumpTo(0);
    });
  }

  Future<void> options() async {
    final result = await showModalBottomSheet<bool>(
      context: context,
      showDragHandle: true,
      builder: (ctx) => SafeArea(
        child: Padding(
          padding: const EdgeInsets.fromLTRB(12, 0, 12, 28),
          child: SwitchListTile(
            title: const Text('Хранить историю в этом чате'),
            subtitle: const Text(
              'Сохраняет правки и удалённые сообщения. При выключении сохранённые копии стираются.',
            ),
            value: room.remember,
            onChanged: (v) => Navigator.pop(ctx, v),
          ),
        ),
      ),
    );
    if (result != null && mounted) await widget.store.remember(room, result);
  }

  Future<void> edit(DemoMessage msg) async {
    var text = msg.text;
    final result = await showDialog<String>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Изменить сообщение'),
        content: TextFormField(
          autofocus: true,
          initialValue: text,
          minLines: 1,
          maxLines: 5,
          maxLength: 4000,
          decoration: const InputDecoration(labelText: 'Текст'),
          onChanged: (v) => text = v,
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(ctx),
            child: const Text('Отмена'),
          ),
          FilledButton(
            onPressed: () {
              if (text.trim().isNotEmpty) Navigator.pop(ctx, text);
            },
            child: const Text('Сохранить'),
          ),
        ],
      ),
    );
    if (result != null && mounted) await widget.store.edit(room, msg, result);
  }

  Future<void> history(DemoMessage msg) => showModalBottomSheet<void>(
    context: context,
    showDragHandle: true,
    isScrollControlled: true,
    builder: (ctx) => SafeArea(
      child: ConstrainedBox(
        constraints: BoxConstraints(
          maxHeight: MediaQuery.sizeOf(ctx).height * .72,
        ),
        child: ListView(
          shrinkWrap: true,
          padding: const EdgeInsets.fromLTRB(20, 0, 20, 24),
          children: [
            Text(
              'История правок',
              style: Theme.of(ctx).textTheme.headlineSmall,
            ),
            ListTile(
              contentPadding: EdgeInsets.zero,
              title: Text(msg.text),
              subtitle: Text(
                msg.deleted ? 'Перед удалением' : 'Текущая версия',
              ),
            ),
            for (final rev in msg.history.reversed)
              ListTile(
                contentPadding: EdgeInsets.zero,
                leading: const Icon(Icons.history),
                title: Text(rev['text'] as String),
                subtitle: Text('До правки в ${clock(rev['time'] as int)}'),
              ),
          ],
        ),
      ),
    ),
  );

  Future<void> actions(DemoMessage msg) async {
    final choice = await showModalBottomSheet<String>(
      context: context,
      showDragHandle: true,
      builder: (ctx) => SafeArea(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            if (!msg.deleted)
              ListTile(
                leading: const Icon(Icons.edit_outlined),
                title: const Text('Изменить'),
                onTap: () => Navigator.pop(ctx, 'edit'),
              ),
            if (msg.history.isNotEmpty)
              ListTile(
                leading: const Icon(Icons.history),
                title: const Text('История правок'),
                onTap: () => Navigator.pop(ctx, 'history'),
              ),
            if (!msg.deleted)
              ListTile(
                leading: const Icon(Icons.delete_outline),
                title: const Text('Удалить сообщение'),
                onTap: () => Navigator.pop(ctx, 'delete'),
              ),
            if (msg.deleted && msg.history.isEmpty)
              const ListTile(
                leading: Icon(Icons.history),
                title: Text('Сообщение было удалено'),
                subtitle: Text('Копия сохранена в этом чате'),
              ),
          ],
        ),
      ),
    );
    if (!mounted) return;
    if (choice == 'edit') await edit(msg);
    if (choice == 'history') await history(msg);
    if (choice == 'delete') await widget.store.remove(room, msg);
  }

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    return Scaffold(
      appBar: AppBar(
        titleSpacing: 0,
        title: Row(
          children: [
            RoomIcon(notes: room == widget.store.rooms.last, size: 36),
            const SizedBox(width: 10),
            Flexible(child: Text(room.name, overflow: TextOverflow.ellipsis)),
          ],
        ),
        actions: [
          IconButton(
            tooltip: 'Журнал чата',
            icon: const Icon(Icons.history),
            onPressed: () {
              final records = room.messages
                  .where((m) => m.deleted || m.history.isNotEmpty)
                  .map(
                    (m) => JournalEntry(
                      m.text,
                      m.deleted,
                      m.sent,
                      m.history.map((v) => v['text'] as String).toList(),
                    ),
                  )
                  .toList();
              Navigator.push(
                context,
                MaterialPageRoute<void>(
                  builder: (_) =>
                      ChatJournal(entries: records, room: room.name),
                ),
              );
            },
          ),
          IconButton(
            onPressed: options,
            tooltip: 'Настройки чата',
            icon: const Icon(Icons.tune_rounded),
          ),
        ],
      ),
      body: SafeArea(
        top: false,
        child: Column(
          children: [
            Expanded(
              child: ListenableBuilder(
                listenable: widget.store,
                builder: (_, child) => room.messages.isEmpty
                    ? const Center(child: Text('Пока нет сообщений'))
                    : ListView.builder(
                        controller: scroll,
                        reverse: true,
                        padding: const EdgeInsets.fromLTRB(14, 8, 14, 14),
                        itemCount: room.messages.length,
                        itemBuilder: (_, i) {
                          final msg =
                              room.messages[room.messages.length - 1 - i];
                          final foreground = msg.deleted
                              ? s.onSurfaceVariant
                              : msg.mine
                              ? s.onPrimaryContainer
                              : s.onSurface;
                          final tint = msg.deleted
                              ? s.surfaceContainerLow
                              : msg.mine
                              ? s.primaryContainer
                              : s.surfaceContainerHigh;
                          final shape = BorderRadius.only(
                            topLeft: const Radius.circular(20),
                            topRight: const Radius.circular(20),
                            bottomLeft: Radius.circular(msg.mine ? 20 : 6),
                            bottomRight: Radius.circular(msg.mine ? 6 : 20),
                          );
                          return Align(
                            alignment: msg.mine
                                ? Alignment.centerRight
                                : Alignment.centerLeft,
                            child: Container(
                              margin: const EdgeInsets.symmetric(vertical: 4),
                              constraints: BoxConstraints(
                                maxWidth:
                                    MediaQuery.sizeOf(
                                      context,
                                    ).width.clamp(250.0, 620.0).toDouble() *
                                    .79,
                              ),
                              child: Material(
                                color: tint,
                                borderRadius: shape,
                                child: InkWell(
                                  borderRadius: shape,
                                  onTap: () => actions(msg),
                                  onLongPress: () => actions(msg),
                                  child: Padding(
                                    padding: const EdgeInsets.symmetric(
                                      horizontal: 14,
                                      vertical: 9,
                                    ),
                                    child: Column(
                                      mainAxisSize: MainAxisSize.min,
                                      crossAxisAlignment:
                                          CrossAxisAlignment.start,
                                      children: [
                                        if (msg.deleted)
                                          Text(
                                            'Удалено',
                                            style: TextStyle(
                                              color: s.error,
                                              fontWeight: FontWeight.w600,
                                            ),
                                          ),
                                        Text(
                                          msg.text,
                                          style: TextStyle(
                                            color: foreground,
                                            fontSize: 16,
                                          ),
                                        ),
                                        const SizedBox(height: 3),
                                        Text(
                                          '${msg.edited ? "Изменено · " : ""}${clock(msg.sent)}',
                                          style: Theme.of(context)
                                              .textTheme
                                              .labelSmall
                                              ?.copyWith(color: foreground),
                                        ),
                                      ],
                                    ),
                                  ),
                                ),
                              ),
                            ),
                          );
                        },
                      ),
              ),
            ),
            Align(
              alignment: Alignment.centerLeft,
              child: TextButton.icon(
                onPressed: () => send(incoming: true),
                icon: const Icon(Icons.south_west_rounded, size: 16),
                label: const Text('Добавить входящее'),
              ),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(12, 0, 12, 8),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.end,
                children: [
                  Expanded(
                    child: TextField(
                      controller: input,
                      maxLength: 4000,
                      minLines: 1,
                      maxLines: 4,
                      decoration: InputDecoration(
                        hintText: 'Сообщение',
                        counterText: '',
                        filled: true,
                        fillColor: s.surfaceContainerHigh,
                        border: OutlineInputBorder(
                          borderRadius: BorderRadius.circular(24),
                          borderSide: BorderSide.none,
                        ),
                      ),
                    ),
                  ),
                  const SizedBox(width: 8),
                  IconButton.filled(
                    onPressed: send,
                    tooltip: 'Отправить',
                    icon: const Icon(Icons.arrow_upward_rounded),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }
}
