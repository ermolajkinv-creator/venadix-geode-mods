import 'package:flutter/services.dart' show appFlavor;

bool get isWinterMax => appFlavor == 'winter';
