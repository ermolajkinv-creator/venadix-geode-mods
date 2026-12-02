List<Map<String, dynamic>> appendMessageRevision(
    List<Map<String, dynamic>>? current,
    String? oldText,
    int time,
  ) {
    final list = current != null
        ? List<Map<String, dynamic>>.from(current)
        : <Map<String, dynamic>>[];
    if (list.isNotEmpty && (list.last['text'] as String?) == oldText) {
      return list;
    }
    list.add({'text': oldText, 'time': time});
    return list;
  }
