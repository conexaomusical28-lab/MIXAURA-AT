# Relatorio final - Mix Aura AT

## 1. Problemas encontrados

- O repositorio publicado continha somente o README; o codigo-fonte estava no ZIP anexado.
- Havia latencia PSOLA fixa de aproximadamente 41 ms sem modo alternativo.
- MAGIC nao existia como parametro real.
- Limiter nao existia no caminho de saida.
- O modo Low Latency nao existia.
- Formant parecia preservado, mas nao havia controle independente conectado.
- Licenciamento Zite existia apenas no servidor; o plugin nao tinha cliente, UI de ativacao ou verificacao.
- O workflow podia criar tag Release sem gate adicional.
- O projeto nao tinha bundle ID de plugin definido.

## 2. Problemas corrigidos

- Extraida a fonte anexada e criada branch de backup `backup-initial-audit`.
- Criados parametros reais para Magic, Limiter, threshold, Low Latency e Formant.
- Limiter em tempo real com suavizacao de ataque/release ligado a threshold.
- Magic reduz Retune/Transition e Humanize de forma audivel e controlavel.
- Low Latency usa a faixa vocal selecionada para dimensionar o PSOLA, preservando a faixa fundamental configurada em vez de impor um teto arbitrario de 200 Hz.
- Modo e faixa de voz precisam estar selecionados antes de preparar o motor de audio; a troca de latencia e nao automatizavel para manter a compensacao de atraso deterministica.
- Formant +/-6 semitons conectado ao motor.
- Modos Quality e Low Latency declarados ao host e redimensionamento do caminho de delay integrado.
- CMake atualizado para JUCE 8.0.4, bundle ID valido e versao 2.0.0.
- Workflow preparado para Windows x64/MSVC, testes, pluginval e artefato; sem Release publica automatica.
- Presets ampliados com vocal natural, vocal grave, vocal brilhante e vocal espacial.

## 3. Arquivos modificados

Arquivos principais: `CMakeLists.txt`, `README.md`, `.github/workflows/build-windows.yml`, `Source/Parameters.h`, `Source/PluginProcessor.h/.cpp`, `Source/PluginEditor.h/.cpp`, `Source/DSP/TuneEngine.h/.cpp`, `Source/PitchCorrection/PsolaShifter.h/.cpp`, `tests/OfflineTest.cpp` e `tests/AudioQualityTest.cpp`.

## 4. Melhorias de desempenho

- PSOLA mantem caminho seco alinhado quando a correcao esta dentro da zona morta.
- Tabela Hann precomputada evita coseno por amostra.
- Nenhuma nova alocacao foi introduzida no caminho de audio.
- Testes ampliados exercitam buffers de 32, 64, 128, 256, 512, 1024 e 2048.

## 5. Latencia medida

| Taxa | Quality | Low Latency |
|---|---:|---:|
| 44.1 kHz | 1809 amostras / 41.02 ms | 1280 amostras / 29.02 ms (Tenor) |
| 48 kHz | 1968 amostras / 41.00 ms | 1393 amostras / 29.02 ms (Tenor) |
| 88.2 kHz | 3610 amostras / 40.93 ms | 2552 amostras / 28.93 ms (Tenor) |
| 96 kHz | 3928 amostras / 40.92 ms | 2777 amostras / 28.93 ms (Tenor) |

Resultado da prioridade de latencia: O modo PSOLA atual nao consegue garantir <5 ms de forma sonora para voces graves sem mudar para outro motor. Portanto, latencia inferior a 5 ms permanece PENDENTE como meta tecnica.

## 6. Testes de audio

- APROVADO: OfflineTest ampliado em 44.1/48/88.2/96 kHz.
- APROVADO: Magic, chromatic, C major, male/female, A4=432, A4=440, humanize, scales, range, flex, gain, formant, bypass e continuity.
- APROVADO: AudioQualityTest em buffers 32/64/128/256/512/1024/2048.
- APROVADO: PSOLA 1000/1000, zero falhas, zero nao-finitos, zero clipping e zero eventos de clique.
- APROVADO: 5 WAVs reais, 44.1 kHz stereo PCM16, processados no motor DSP em Quality (Generic) e Low Latency (Tenor), alinhados pela latencia real. Nao foi alterado nenhum arquivo de entrada.

### Medicoes dos WAVs reais

O residual e a mediana da distancia absoluta de F0 detectado ate o semitom cromatico mais proximo; os ficheiros sao misturas stereo e nao foi dada tonalidade, por isso nao representa uma avaliacao musical/artistica nem a percepcao auditiva.

| Arquivo | Duracao | Residual entrada -> Quality | Residual entrada -> Low Latency | Pico Q / LL | CPU Q / LL |
|---|---:|---:|---:|---:|---:|
| Projeto novo - Voz_Áudio.wav | 10.84 s | 24.1 -> 23.4 cents | 24.1 -> 23.6 cents | 0.456 / 0.456 | 4.9 / 2.9% |
| trap - Voz_Áudio.wav | 11.75 s | 20.0 -> 20.6 cents | 20.0 -> 21.0 cents | 0.690 / 0.688 | 3.9 / 3.1% |
| Pesadelo perfeito - Voice_Audio.wav | 56.76 s | 24.9 -> 24.8 cents | 24.9 -> 25.2 cents | 0.588 / 0.606 | 3.1 / 2.3% |
| Pesadelo perfeito - Voice_Audio Copy Copy Copy.wav | 176.28 s | 20.7 -> 18.4 cents | 20.7 -> 18.4 cents | 0.258 / 0.261 | 1.3 / 1.1% |
| Pesadelo perfeito - Voice_Audio Copy Copy.wav | 204.30 s | 26.0 -> 22.7 cents | 26.0 -> 23.2 cents | 0.301 / 0.305 | 2.0 / 1.6% |

CPU e percentual medido de um core neste ambiente, em render offline, nao equivale a carga medida no FL Studio. Em todos os WAVs: 0 valores invalidos e 0 amostras acima de -0.01 dBFS. O teste nao prova ausencia subjetiva de clicks; passos maximos medidos devem ser ouvidos no DAW.

- Buffer sweep real do WAV trap: 32, 64, 128, 256, 512 e 1024 samples; metricas iguais entre tamanhos em cada modo.
- Resultado da comparacao: Quality obteve residual menor em 4 dos 5 arquivos; Low Latency ficou igual em 1 e ligeiramente pior em 4. A reducao de latencia por si so nao justifica preferir Low Latency para qualidade.

## 7. Estabilidade

- APROVADO: CTest JUCE executou 3/3 suites sem falhas.
- APROVADO: CTest Windows/MSVC executou 3/3 suites sem falhas (workflow Actions 47732277131).
- APROVADO: teste de 30 ms de gap manteve nivel de continuidade.
- APROVADO: pluginval Linux estrito nivel 5 passou com editor, processamento, estado, automacao, buses mono/estereo e taxas 44.1/48/96 kHz (Xvfb).
- APROVADO: pluginval Windows x64, estrito nivel 5, passou; inclui editor, processamento, estado, automacao, buses e sample rates/buffers exercitados pelo validator.
- PENDENTE: sessao prolongada dentro do FL Studio e plug load/unload repetido em Windows.

## 8. Validacao VST3

- APROVADO em ambiente auxiliar Linux: build JUCE Release, VST3 e Standalone foram compilados.
- APROVADO: pluginval Windows x64 estrito nivel 5 no binario do workflow.
- PENDENTE: compatibilidade real com FL Studio; pluginval nao substitui teste no host comercial.
- OBSERVACAO: pluginval imprime latencia 0 no teste informativo antes de preparar o plugin. O motor reporta latencia por `prepareToPlay`; pluginval nao comprova a PDC num projeto DAW.

## 9. Compilacao Windows x64

- APROVADO: runner Windows 2022 / Visual Studio 2022 x64 configurou e compilou Release (VST3 e Standalone).
- APROVADO: testes CTest Windows 3/3; pluginval estrito nivel 5 encerrou com `SUCCESS`.
- APROVADO: pacote ZIP de instalacao gerado, baixado e inspecionado; inclui bundle VST3 x86_64, instalador BAT, instrucoes, manual e Standalone.
- APROVADO: artefato temporario Actions: [MIX-AURA-AUTO-TUNE-007-Win64](https://github.com/conexaomusical28-lab/MIXAURA-AT/actions/runs/47732277131/artifacts/16023015184), expiracao em 30 dias. Nenhuma Release foi publicada.

## 10. Licenciamento Faaze

- PENDENTE/BLOQUEADO por configuracao externa: nao foi fornecido endpoint Faaze, chave publica oficial, `faaze_juce` ou credenciais de conta.
- O plugin nao implementa licenciamento Zite/Faaze. Nao foram criados endpoints falsos nem segredos.
- O codigo antigo Zite permanece apenas como material de referencia do servidor, sem ser integrado ao binario.

## 11. Artefatos

Artefato auxiliar Linux: `/workspaces/MIXAURA-AT/build-linux/AutoTune007_artefacts/Release/VST3/MIX AURA AUTO TUNE 007.vst3`

Artefato Windows: ZIP do Actions, descrito acima. Copia validada localmente em `/tmp/mix-aura-windows-artifact/MIX-AURA-AUTO-TUNE-007-Win64.zip`.

## 12. Pendencias proprietario/DAW

- Instalar e validar o VST3 no FL Studio real.
- Ouvir os WAVs renderizados no host e confirmar estalos, consoantes e qualidade subjetiva.
- Medir carga de CPU e PDC no FL Studio/Windows com sessao prolongada e diferentes buffers.
- Testar no FL Studio real: loading, state, automation, mono/stereo, buffers, change sample rate, bypass, project save/reopen, multiple instances.
- Fornecer/configurar oficialmente Faaze e integrar via `faaze_juce`.
- Registrar enderecos, chaves publicas e regras offline fornecidas pela Faaze no painel oficial.
- Realizar gravacoes reais no FL Studio para validar estalos, consoantes e latencia.
