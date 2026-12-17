# Developer Center
USB Dev is the existing device interface, not a new SDK or arbitrary shell.
## Identify before controlling
Use the existing controller and documented HELLO/CAPS handshake. A COM number is not hardware identity. Compatibility follows protocol and capabilities.
## Trust model
- Physically enable the development session.
- Pair the trusted computer when active control requires it.
- Use only permitted, bounded actions. App policy can refuse remote input.
- Independently observe state or a receipt. A sent command is not proof of completion.
- Release the controller lease when finished. Do not compete with PussyPulse for the serial connection.
## Observation and limits
Supported routes expose runtime/app state, screenshots, logs and export. Use only currently documented commands. This website sends none.
PussyInk input is policy-restricted. Observation does not override that restriction. USB Dev does not authorize flash, erase, reset, arbitrary shell access or external network actions.
Historical v0.4.52 control evidence does not establish complete v0.4.69 acceptance. Logs/captures may contain private lab identifiers and are not public assets.
