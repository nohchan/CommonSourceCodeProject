#!/bin/bash
osascript -l JavaScript -e "var app = Application.currentApplication(); app.includeStandardAdditions = true; app.chooseFile({withPrompt: \"$1\", defaultLocation: Path(\"$2\")}).toString();" 2>/dev/null
