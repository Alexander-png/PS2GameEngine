"""Run with python3 -m unittest discover -s converter/tools."""
import unittest
from roompack import cull_hidden_tiles


def tile(**changes):
    item = dict(kind="tile", key=(1, 0), depth=3, ax=0, ay=0, rx=0, ry=0,
                sx=0, sy=0, w=2, h=2, scx=1, scy=1, rot=0, color=0xffffffff)
    return dict(item, **changes)


class Tiles:
    idx = {(1, 0), (1, 1)}

    def load(self, key):
        # T8 index 8 uses CLUT entry 16. T4 index 1 is in the high nibble.
        if key == (1, 0):
            return 1, bytes(67) + b'\x80' + bytes(956), 3, 2, 4, bytes([8, 8, 8, 0] * 2)
        return 0, bytes(7) + b'\x80' + bytes(56), 3, 2, 4, bytes([0x10, 1] * 2)


class Occlusion(unittest.TestCase):
    def test_stable_order_and_containment(self):
        front = tile(ax=-1, w=3)
        sprite = dict(kind="spr")
        self.assertEqual(cull_hidden_tiles(Tiles(), [tile(), sprite, front]), [sprite, front])
        self.assertEqual(cull_hidden_tiles(Tiles(), [front, tile()]), [front, tile()])

    def test_packed_nibbles_and_transparency(self):
        front = tile(key=(1, 1), sx=1)
        self.assertEqual(cull_hidden_tiles(Tiles(), [tile(), front]), [front])
        front["sx"] = 0
        self.assertEqual(len(cull_hidden_tiles(Tiles(), [tile(), front])), 2)

    def test_unsafe_occluders(self):
        for changes in (dict(depth=4), dict(ax=1), dict(ay=-1), dict(scx=-1), dict(scy=2),
                        dict(rot=1), dict(color=0x80ffffff), dict(kind="bg"), dict(kind="grid"),
                        dict(key=(1, 2)), dict(sx=2), dict(rx=1)):
            with self.subTest(changes=changes):
                items = [tile(), tile(**changes)]
                self.assertEqual(cull_hidden_tiles(Tiles(), items), items)
