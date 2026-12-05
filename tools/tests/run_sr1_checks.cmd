@echo off
setlocal
cd /d "%~dp0..\.."
if not defined SR1_PYTHON set "SR1_PYTHON=python"
"%SR1_PYTHON%" tools\tests\sr1_source_check.py --strict || exit /b 1
for %%T in (scene_transition scene_load polymorphism farm_play_loop farm_input_visibility farm_runtime_view farm_experience farm_start_presentation farm_action_particles farm_time_advance farm_brush_play title_pond) do (
    echo [SR1] %%T
    call "%~dp0run_%%T_test.cmd" || exit /b 1
)
echo [SR1] Source scan and regression suites passed.
