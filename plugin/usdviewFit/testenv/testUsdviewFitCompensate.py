#
# Copyright 2026 Raphael Jouretz
#
# Licensed under the MIT License: see the LICENSE file.
#

import os
import unittest

from pxr import Usd

import usdviewFit
from usdviewFit import _usdviewFit as _compensate

# Metres.
_TOLERANCE = 1e-6

_LEG_SWITCH = "/Figure/Rig/Controls/Leg_Upper.avars:switch"
_FIGURE_SWITCH = (
    "/Figure/Rig/Controls/Hip/Spine_L3/Spine_T12/Spine_T6/Spine_T1/"
    "Clavicle_L/Scapula_Main_L/Arm_Upper_L.avars:switch")


class _UsdviewApi(object):
    '''What the FK / IK buttons read of usdview's API.'''

    def __init__(self, stage, time):
        self.stage = stage
        self.frame = Usd.TimeCode(time)


def _GetFarthest(before, after):
    '''Returns how far the joints moved and turned, at most: metres, and the
       largest change of a rotation's 9 numbers.'''
    moved = max(
        (a.ExtractTranslation() - b.ExtractTranslation()).GetLength()
        for a, b in zip(after, before))
    turned = max(
        abs(a[i][j] - b[i][j])
        for a, b in zip(after, before) for i in range(3) for j in range(3))
    return moved, turned


class TestUsdviewFitCompensate(unittest.TestCase):

    def _Switch(self, shot, switchPath, time, compensate):
        '''Switches the limb to its other rig at time, on a stage of its own,
           and returns how far it moved and turned.'''
        stage = Usd.Stage.Open(shot)
        switch = stage.GetAttributeAtPath(switchPath)
        _, spaces = usdviewFit._GetLimb(switch)
        # The limb's two bones and its end bone.
        self.assertEqual(len(spaces), 3)
        before = _compensate.spaces(time, spaces)

        current = switch.Get(time)
        other = next(token for token in switch.GetMetadata("allowedTokens")
                     if token != current)
        usdviewFit._Switch(
            _UsdviewApi(stage, time), switch, other, compensate)
        self.assertEqual(switch.Get(time), other)
        self.assertFalse([
            layer for layer in stage.GetLayerStack(includeSessionLayers=False)
            if layer.dirty])
        return _GetFarthest(before, _compensate.spaces(time, spaces))

    def test_KeepPose(self):
        # The leg: out of the IK at the bottom of the squat, into it at the
        # top of the curl.
        cases = [
            ("leg/shot.usda", _LEG_SWITCH, 56),
            ("leg/shot.usda", _LEG_SWITCH, 18)]

        # The figure's arm, on looped curves: inside the looped part, and
        # after it. The figure is not published: only if present.
        if os.path.isfile("figure/shot.usda"):
            cases += [
                ("figure/shot.usda", _FIGURE_SWITCH, 15),
                ("figure/shot.usda", _FIGURE_SWITCH, 130)]

        for shot, switchPath, time in cases:
            moved, turned = self._Switch(shot, switchPath, time, True)
            self.assertLess(moved, _TOLERANCE, (shot, time))
            # The figure's hand keeps its turn too. The leg's tip has no avars
            # to keep one, and nothing shows it.
            if not shot.startswith("leg"):
                self.assertLess(turned, _TOLERANCE, (shot, time))

    def test_Jump(self):
        # Without compensation, the limb jumps.
        moved, _ = self._Switch("leg/shot.usda", _LEG_SWITCH, 56, False)
        self.assertGreater(moved, 0.01)


if __name__ == '__main__':
    unittest.main()
