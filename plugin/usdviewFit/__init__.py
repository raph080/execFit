#
# Copyright 2026 Raphael Jouretz
#
# Licensed under the MIT License: see the LICENSE file.
#
# Fit > Pose
#
# A usdview window that shows the avars of the joint selected in the prim
# browser and poses them in the session layer.

from pxr import Sdf, Tf, Usd
from pxr.Usdviewq.plugin import PluginContainer
from pxr.Usdviewq.qt import QtCore, QtWidgets

# OpenExec's switch compensation, in C++.
from usdviewFit import _usdviewFit as _compensate

_WINDOW_NAME = "fitPose"


def _GetAvars(prim):
    '''Returns a prim's double and token avars.'''
    types = (Sdf.ValueTypeNames.Double, Sdf.ValueTypeNames.Token)
    return [attr for attr in prim.GetAuthoredAttributes()
            if attr.GetName().startswith("avars:")
            and attr.GetTypeName() in types]


def _GetSelectedJoint(usdviewApi):
    '''Returns the selected prim's nearest IrJointScope with avars.'''
    prim = usdviewApi.dataModel.selection.getFocusPrim()
    while prim and not prim.IsPseudoRoot():
        if prim.GetTypeName() == "IrJointScope" and _GetAvars(prim):
            return prim
        prim = prim.GetParent()
    return None


def _SetValue(usdviewApi, attr, value):
    '''Authors value in the session layer, over the files' curves.'''
    stage = usdviewApi.stage
    with Usd.EditContext(stage, stage.GetSessionLayer()):
        attr.Set(value)


def _GetLimb(switch):
    '''Returns the avars of the rigs switch picks between, and the posed
       spaces of the joints it poses.'''
    stage = switch.GetStage()
    controllers = [
        prim for prim in stage.Traverse()
        if prim.GetTypeName() == "IrSwitchController"
        and switch.GetPath() in prim.GetAttribute("switch").GetConnections()]
    posed = {prim.GetPath() for prim in controllers}
    spaces = [
        prim.GetAttribute("posed:space") for prim in stage.Traverse()
        if prim.GetTypeName() == "IrJointScope"
        and any(path.GetPrimPath() in posed for path in
                prim.GetAttribute("posed:space").GetConnections())]

    # Walk upstream of the switch's controllers, through every connection, to
    # the joint scopes' avars.
    avars = {}
    seen = set()
    stack = list(controllers)
    while stack:
        prim = stack.pop()
        if prim.GetPath() in seen:
            continue
        seen.add(prim.GetPath())
        for attr in prim.GetAttributes():
            for path in attr.GetConnections():
                source = stage.GetAttributeAtPath(path)
                if not source:
                    continue
                if source.GetPrim().GetTypeName() != "IrJointScope":
                    stack.append(source.GetPrim())
                elif (source.GetName().startswith("avars:") and
                      source.GetTypeName() == Sdf.ValueTypeNames.Double):
                    avars[path] = source
    return list(avars.values()), spaces


def _Switch(usdviewApi, switch, value, compensate):
    '''Sets switch to value; with compensate, also sets the avars that keep
       the pose, so the limb does not jump.'''
    avars, spaces = _GetLimb(switch) if compensate else ([], [])
    if spaces:
        time = usdviewApi.frame.GetValue()
        desiredValues = _compensate.desiredAvars(
            time, switch, value, avars, spaces)
        for avar, desired in zip(avars, desiredValues):
            # Only the avars the picked rig needs are changed: the others keep
            # the files' curves.
            current = avar.Get(usdviewApi.frame) or 0.0
            if desired is not None and abs(desired - current) > 1e-9:
                _SetValue(usdviewApi, avar, desired)
    _SetValue(usdviewApi, switch, value)


def _MakeRow(*widgets):
    '''Returns widgets laid side by side, without margins.'''
    row = QtWidgets.QWidget()
    layout = QtWidgets.QHBoxLayout(row)
    layout.setContentsMargins(0, 0, 0, 0)
    for widget in widgets:
        layout.addWidget(widget)
    return row


class _PoseWindow(QtWidgets.QWidget):
    '''The selected joint's avars at usdview's frame: a slider each, and FK /
       IK buttons for a switch.'''

    def __init__(self, usdviewApi):
        super(_PoseWindow, self).__init__(
            usdviewApi.qMainWindow, QtCore.Qt.Tool)
        self.setObjectName(_WINDOW_NAME)
        self.setWindowTitle("Pose")
        self._usdviewApi = usdviewApi
        self._refreshFunctions = []

        layout = QtWidgets.QVBoxLayout(self)
        self._title = QtWidgets.QLabel()
        self._form = QtWidgets.QFormLayout()
        self._keepPose = QtWidgets.QCheckBox(
            "Keep the pose when switching FK / IK")
        self._keepPose.setChecked(True)
        self._keepPose.setToolTip(
            "OpenExec inverts the rig for the other rig's avars, so the limb "
            "does not jump")
        clearButton = QtWidgets.QPushButton("↺  Clear edits")
        clearButton.clicked.connect(self.clearEdits)
        layout.addWidget(self._title)
        layout.addLayout(self._form)
        layout.addWidget(self._keepPose)
        layout.addWidget(clearButton)
        layout.addStretch()

        # The window lives as long as usdview's: hidden when closed, it never
        # needs disconnecting.
        usdviewApi.dataModel.selection.signalPrimSelectionChanged.connect(
            self.rebuild)
        frameSlider = usdviewApi.qMainWindow.findChild(
            QtWidgets.QSlider, "frameSlider")
        if frameSlider:
            frameSlider.valueChanged.connect(self.refresh)
        self.resize(400, 260)

    def refresh(self, *args):
        '''Shows each avar's value at usdview's frame.'''
        for refreshFunction in self._refreshFunctions:
            refreshFunction()

    def rebuild(self, *args):
        '''Shows the selected joint's avars.'''
        while self._form.rowCount():
            self._form.removeRow(0)
        self._refreshFunctions = []

        joint = _GetSelectedJoint(self._usdviewApi)
        if joint:
            self._title.setText("<b>%s</b>" % joint.GetName())
        else:
            self._title.setText("Select a joint in the prim browser.")

        avars = _GetAvars(joint) if joint else []
        self._keepPose.setVisible(any(
            attr.GetTypeName() == Sdf.ValueTypeNames.Token
            for attr in avars))
        for attr in avars:
            if attr.GetTypeName() == Sdf.ValueTypeNames.Token:
                row = self._makeSwitchRow(attr)
            else:
                row = self._makeSliderRow(attr)
            self._form.addRow(attr.GetName().split(":")[-1], row)
        self.refresh()

    def clearEdits(self):
        '''Clears the session layer's values for every joint's avars: a
           switch's compensation edits other joints.'''
        stage = self._usdviewApi.stage
        sessionLayer = stage.GetSessionLayer()
        for prim in stage.Traverse():
            if prim.GetTypeName() != "IrJointScope":
                continue
            for attr in _GetAvars(prim):
                spec = sessionLayer.GetAttributeAtPath(attr.GetPath())
                if spec:
                    spec.ClearDefaultValue()
        self.refresh()

    def _makeSliderRow(self, attr):
        '''Returns a slider over a double avar: tenths of a degree, or
           millimetres for a translation.'''
        isTranslation = attr.GetName().split(":")[-1] in ("tx", "ty", "tz")
        scale, limit = (1000, 1.0) if isTranslation else (10, 180.0)
        slider = QtWidgets.QSlider(QtCore.Qt.Horizontal)
        slider.setRange(round(-limit * scale), round(limit * scale))
        label = QtWidgets.QLabel()
        label.setMinimumWidth(60)

        def showValue(sliderValue):
            if isTranslation:
                label.setText("%.3f m" % (sliderValue / scale))
            else:
                label.setText("%.1f°" % (sliderValue / scale))

        def onValueChanged(sliderValue):
            _SetValue(self._usdviewApi, attr, sliderValue / scale)
            showValue(sliderValue)

        def refresh():
            # Shows the value without authoring it.
            value = attr.Get(self._usdviewApi.frame) or 0.0
            slider.blockSignals(True)
            slider.setValue(round(value * scale))
            slider.blockSignals(False)
            showValue(slider.value())

        slider.valueChanged.connect(onValueChanged)
        self._refreshFunctions.append(refresh)
        return _MakeRow(slider, label)

    def _makeSwitchRow(self, attr):
        '''Returns one button per allowedToken of a switch, named by
           customData's labels, such as FK and IK.'''
        labels = attr.GetCustomDataByKey("labels") or {}
        buttons = {}
        group = QtWidgets.QButtonGroup(self)
        for token in attr.GetMetadata("allowedTokens"):
            button = QtWidgets.QPushButton(labels.get(token, token))
            button.setCheckable(True)
            button.clicked.connect(
                lambda checked, token=token: self._onSwitch(attr, token))
            group.addButton(button)
            buttons[token] = button

        def refresh():
            # Checks the button of the switch's value.
            button = buttons.get(attr.Get(self._usdviewApi.frame))
            if button:
                button.setChecked(True)

        self._refreshFunctions.append(refresh)
        return _MakeRow(*buttons.values())

    def _onSwitch(self, attr, token):
        _Switch(self._usdviewApi, attr, token, self._keepPose.isChecked())
        self.refresh()


def _OpenPoseWindow(usdviewApi):
    '''Shows the Pose window, made the first time.'''
    window = usdviewApi.qMainWindow.findChild(_PoseWindow, _WINDOW_NAME)
    if not window:
        window = _PoseWindow(usdviewApi)
    window.rebuild()
    window.show()
    window.raise_()


class FitPluginContainer(PluginContainer):

    def registerPlugins(self, plugRegistry, usdviewApi):
        self._poseCommand = plugRegistry.registerCommandPlugin(
            "FitPluginContainer.pose", "Pose", _OpenPoseWindow)

    def configureView(self, plugRegistry, plugUIBuilder):
        plugUIBuilder.findOrCreateMenu("Fit").addItem(self._poseCommand)


Tf.Type.Define(FitPluginContainer)
