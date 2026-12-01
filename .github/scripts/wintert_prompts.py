"""Choices used only in the fresh emulator profile."""
def dismiss_optional(root, touch):
    nodes = list(root.iter("node"))
    visible = {n.get("text", "") for n in nodes}
    choices = (
        ({"Help fix crashes?", "Помочь исправлять вылеты?"}, {"No", "Нет"}),
        ({"Welcome to WinterT", "Добро пожаловать в WinterT"}, {"Skip", "Пропустить"}),
        ({"Support the upstream author?", "Поддержать автора базового мода?",
          "Enjoying MargyT?", "Нравится MargyT?"}, {"Never remind me", "Больше не напоминать"}),
    )
    for titles, buttons in choices:
        if visible.intersection(titles):
            button = next((n for n in nodes if n.get("text") in buttons), None)
            if button is not None:
                touch(button)
                return True
    return False
