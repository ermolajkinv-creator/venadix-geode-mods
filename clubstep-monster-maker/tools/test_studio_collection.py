"""Check the grid footprint of the objects serialized for each studio head."""
import math
import unittest

from studio_collection import originals, SIZES


def bounds(records):
    boxes = []
    for obj in records:
        x, y = float(obj[2]), float(obj[3])
        angle = math.radians(float(obj[6]))
        w, h = SIZES[int(obj[1])]
        w *= float(obj[128])
        h *= float(obj[129])
        dx = (w*abs(math.cos(angle)) + h*abs(math.sin(angle)))/2
        dy = (w*abs(math.sin(angle)) + h*abs(math.cos(angle)))/2
        boxes.append((x-dx, y-dy, x+dx, y+dy))
    return (min(b[0] for b in boxes), min(b[1] for b in boxes),
            max(b[2] for b in boxes), max(b[3] for b in boxes))


class StudioFootprintTest(unittest.TestCase):
    def test_five_by_three_in_both_finishes(self):
        heads = list(originals())
        self.assertEqual(len(heads), 26)
        for name, drawing in heads:
            blocks = [obj for obj in drawing.base if obj[1] == "1"]
            for mode, pieces in (("body", blocks), ("original", drawing.base),
                                 ("detailed", drawing.base+drawing.details)):
                with self.subTest(head=name, mode=mode):
                    for actual, expected in zip(bounds(pieces), (-75, 0, 75, 90)):
                        self.assertAlmostEqual(actual, expected, delta=.001)


if __name__ == "__main__":
    unittest.main()
