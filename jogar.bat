@echo off
rem Abre o Quadra direto no jogo, em tela cheia (Alt+Enter alterna janela).
start "" "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Quadra.uproject" -game -fullscreen
