-- CoolPicker 3.0 Universal Pre-Release QA Launcher (3ds Max 2021 - 2027)
-- Drag & drop into 3ds Max viewport or run via Scripting -> Run Script...
(
    local thisDir = getFilenamePath (getThisScriptFilename())
    local pyScript = thisDir + "qa_suite_universal.py"
    if doesFileExist pyScript then (
        format "[CoolPicker QA] Launching %\n" pyScript
        python.ExecuteFile pyScript
    ) else (
        messageBox ("Cannot find: " + pyScript) title:"CoolPicker QA Error"
    )
)
