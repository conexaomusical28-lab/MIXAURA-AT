# MIX AURA AUTO TUNE 007

Real-time vocal pitch correction plugin (VST3, Windows x64) — C++17, JUCE 8, CMake. Pitch correction only: no effects.

## Controls
- **Corrigir Voz**: detecta a frequência fundamental, escolhe a nota permitida mais próxima da escala e aplica a correção ao áudio via PSOLA. O botão liga/desliga o processamento real.
- **Retune Speed**: controla a velocidade de aproximação à nota-alvo.
- **Note Transition**: suaviza a troca do deslocamento de correção entre notas consecutivas.
- **Humanize**: aumenta gradualmente o tempo de correção em notas sustentadas para preservar expressão.
- **Flex-Tune**: cria uma zona de tolerância em torno da nota; pequenas inflexões passam, mas desvios grandes e notas fora da escala continuam sendo corrigidos.
- **Correction Amount**: intensidade contínua da correção, de 0% (sem alteração de pitch) a 100% (correção completa).
- **Input / Output**: ganho de entrada e saída aplicado ao caminho seco e corrigido.
- **Mix**: mistura suavizada entre o áudio original e o áudio corrigido.
- **Magic**: torna Retune/Transition mais rápidos e reduz Humanize.
- **Limiter + Threshold**: limita picos com ataque e release suavizados.
- **Formant**: ajuste independente de -6 a +6 semitons.
- **Low Latency**: latência depende da Vocal Range selecionada. Exemplo Tenor: aproximadamente 29 ms a 44,1 kHz. Defina o modo/faixa antes de preparar o áudio; reinicie o motor para atualizar PDC no host. Não é automável.
- **A4 Reference** (420–460 Hz): referência de afinação (432 / 440 / 442 Hz).
- **Vocal Range, Root Note e Scale**: seletores compactos; a seleção de escala inclui 14 escalas e Custom.
- **Allowed notes keyboard**: clique nas teclas para incluir/bloquear notas (muda para Custom).
- **Bypass**: comparação A/B alinhada pela latência, também exposta ao host.
- Medidores IN/OUT, nota detectada, nota-alvo, cents e frequência.

## DSP
`Source/PitchDetection` (YIN) → `Source/PitchCorrection` (quantizador de escala, corretor, TD-PSOLA com sincronização de fase e overlap-add normalizado) → `Source/DSP/TuneEngine`.
Quality cobre a faixa vocal completa e mede aproximadamente 41 ms; Low Latency dimensiona o PSOLA pela faixa vocal selecionada e informa a latência real ao host. O valor exato por sample rate está em `RELATORIO_FINAL.md`.

## Build (Windows 10/11)
Requires Visual Studio 2022 (Desktop C++), CMake ≥ 3.22, Git.
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release
```
Output: `build/AutoTune007_artefacts/Release/VST3/MIX AURA AUTO TUNE 007.vst3`. This project builds the VST3 effect only; the Windows workflow runs CTest and pluginval, then uploads an install ZIP as a temporary Actions artifact; it does not publish a GitHub Release.

## Install in FL Studio
Copy the `.vst3` to `C:\Program Files\Common Files\VST3\`, then Options → Manage plugins → Find plugins. Insert on the vocal track's mixer slot.

## GitHub Actions
Push this folder as a repo root; `.github/workflows/build-windows.yml` builds, tests and uploads the VST3 artifact.

## Real recording diagnostics
`AutoTune007RealVoiceTest <16-bit PCM WAV> [block-size ...]` measures both DSP modes without altering the input file. It reports latency, pitch residual, RMS, peaks, sample-step percentiles, clipping/non-finite counts and real-time CPU ratio. This offline diagnostic is not a substitute for auditioning a render in FL Studio.

## Updating
Edit sources, update the version in `project()` in CMakeLists.txt, rebuild, run tests, replace the `.vst3` (FL Studio closed).

## Versao 2.0 - Atualizacao profissional
- Correcao natural: sem cortes entre silabas (correcao mantida em pausas curtas, retorno suave), filtro mediano contra erros de oitava, detector YIN com fallback para voz soprosa e gate em -60 dB.
- Presets de fábrica: AUTOTUNE PESADO, AUTOTUNE EXTREMO, AUTOTUNE NATURAL, TRAP MELODIC, VOZ GRAVE, VOZ AGUDA, FUNK VOCAL, RAP VOCAL, MODO RÁPIDO e CORREÇÃO SUAVE.
- Controles: Key, Scale, Auto Key, Speed, Note Transition, Correction Amount, Humanize, Formant, Vibrato, Flex-Tune, Range, Reference Tuning, Input, Output, Mix, Bypass, Monitor (Corrigido / Original / Delta) e Scale Notes.
- 12 tonalidades (C, C#, D, Eb, E, F, F#, G, Ab, A, Bb, B) e 15 escalas: Chromatic, Major, Minor, Harmonic/Melodic Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, pentatonicas, Blues, Whole Tone e Custom.
- Auto Key com indice de confianca, tom alternativo e aviso de sinal com acompanhamento/acordes.
- Nova interface: medidor de afinacao, grafico de pitch original x corrigido, teclado de notas, medidores IN/OUT.

## Acesso de desenvolvimento
Esta configuração do plugin não inclui cliente de licença, tela de ativação nem validação por senha/chave. O VST3 de desenvolvimento abre diretamente para testes na DAW. O sistema de licenças do painel de vendas é separado e não bloqueia este build.
