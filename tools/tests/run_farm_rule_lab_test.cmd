@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
if not exist generated\rule_lab_tests mkdir generated\rule_lab_tests
cl /nologo /std:c++20 /utf-8 /EHsc /MTd /W4 /DNOMINMAX /Iproject /Iproject\application /Iproject\engine tools\tests\farm_rule_lab_test.cpp tools\tests\farm_rule_widget_test.cpp project\application\editor\FarmRuleCompiler.cpp project\application\editor\FarmRuleWorkspace.cpp project\application\editor\FarmRuleWindow.cpp project\application\editor\FarmRuleWindowLayout.cpp project\application\editor\FarmRuleCodeEditor.cpp project\application\editor\WorkshopAssetsView.cpp project\application\editor\WorkshopMesh.cpp /Iproject\externals\assimp\include project\externals\assimp\lib\Debug\assimp-vc143-mtd.lib generated\outputs\Debug\imgui.lib user32.lib imm32.lib /Fogenerated\rule_lab_tests\ /Fe:generated\rule_lab_tests\test.exe || exit /b 1
generated\rule_lab_tests\test.exe
