# Диспетчер

[Адвент Time Gap, 13 декабря](https://timegap.space/new-year?day=13)

Как провести два состава через общий участок и уложиться в сроки? StationSimulation.cpp отвечает за движение и очередь, StationSnapshot.cpp сохраняет состояние смены.

## Что здесь есть

Исходный код модуля C++ и файл проекта Unreal Engine 5.9.0. Срез CPP59-elqz800d. Все 18 файлов сверены с реестром входных данных сборки.

Для запуска полной игры нужны карты, ресурсы и настройки оригинального проекта. Каталоги Content, Config, Saved, модели, изображения, музыка, плагины, бинарные файлы и пользовательские данные исключены.

## Сборка модуля

Проверено на Windows x64 с Unreal Engine 5.9.0, Visual Studio 2022 с поддержкой разработки игр на C++ и Windows SDK. В PowerShell откройте корень репозитория и укажите свой путь к движку.

~~~powershell
$UE = "C:\Program Files\Epic Games\UE_5.9"
$p = (Resolve-Path .\Advent13_CPP.uproject).Path
& "$UE\Engine\Build\BatchFiles\Build.bat" Advent13_CPPEditor Win64 Development "-Project=$p" -NoHotReloadFromIDE -NoEngineChanges
~~~

При успешной сборке в Binaries/Win64 появится DLL модуля редактора. Для отдельной игры требуется дополнительная подготовка контента и упаковка.

## Лицензия

[MIT](LICENSE) распространяется на собственный код и документацию Ростислава (RosTGs) в этом репозитории. Unreal Engine и сторонние зависимости регулируются собственными лицензиями.
