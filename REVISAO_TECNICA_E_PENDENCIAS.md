# Revisão técnica do Mix Aura AT — 06/12/2026

## Escopo e resultado

Foi inspecionado o código-fonte JUCE/C++ do VST3, os três testes DSP, os relatórios de áudio e a estrutura do servidor de licenças. Foram corrigidos testes automatizados que estavam usando índices de escala errados e um script de instalação que ignorava falhas do CTest. Os testes DSP foram compilados diretamente com GCC e executados.

## Licenciamento — bloqueador antes da venda

- `LicenseServer/` contém endpoints para criar, ativar, validar, desativar e revogar licenças, além de painel administrativo e geração de chaves RSA-3072.
- O teste criptográfico de assinatura RSA passou: assinatura válida aceita e payload alterado rejeitado.
- **A integração do lado do plugin não está neste ZIP.** Não existem `Source/Licensing/LicenseManager.*` nem `Source/GUI/ActivationPanel.*`; `PluginProcessor` e `PluginEditor` não chamam os endpoints; o `CMakeLists.txt` não inclui cliente de licença. Logo, o VST3 atual não pede chave e não aplica bloqueio por licença.
- Não existe senha-mestra dentro do VST3. A administração está desenhada para usar login autenticado no Zite + tabela `License Admins`; a chave privada RSA fica em Secret do servidor. A chave pública deve ser integrada ao cliente quando ele for implementado.
- O painel administrativo agora começa com limite de 1 computador, e o webhook usa 1 como padrão. A integração real de pagamento Faaze e o envio automático de e-mail continuam pendentes.

**Conclusão:** o servidor está parcialmente preparado, mas não se deve afirmar que o plugin está protegido nem publicar/vender até implementar e testar a integração cliente-servidor no C++.

## Áudio e processamento

- `AudioQualityTest`: compilado com GCC e executado — aprovado.
- `PsolaStressTest`: 1000/1000 iterações, sem falhas, valores não finitos, clipping ou eventos de clique detectados — aprovado.
- `OfflineTest`: inicialmente falhava porque os casos de teste usavam índices de escala incompatíveis com `scaleNames()` e esperavam notas cromáticas em escalas maiores. Os casos foram corrigidos para testar corretamente cromático (Custom com as 12 notas), C maior, Eb maior/menor e Dorian. Recompilado e executado — aprovado.
- Os testes são sintéticos e exercitam o motor DSP, não o VST3 dentro de uma DAW. Eles reduzem o risco de erros conhecidos, mas não provam ausência de estalos em gravações reais.

## Compilação do VST3

- A configuração CMake foi tentada. O CMake detectou GCC, mas não conseguiu baixar JUCE 8.0.4 do GitHub porque o ambiente não tinha acesso DNS/rede. Assim, não foi possível compilar o plugin VST3 nesta sessão.
- Não foi executado pluginval nem FL Studio.
- `COMPILAR_E_INSTALAR.bat` foi ajustado para parar e informar erro se o CTest falhar, em vez de continuar a instalação.

## Próximas etapas obrigatórias

1. Implementar no C++ a tela de ativação e o cliente HTTPS para os endpoints de licença.
2. Verificar assinatura RSA no plugin, persistência local vinculada ao dispositivo, período offline e revogação.
3. Configurar/publicar o servidor Zite, cadastrar o e-mail administrador e guardar a chave privada nos Secrets.
4. Compilar no Windows com Visual Studio 2022 + JUCE, executar CTest e pluginval.
5. Testar ativação, licença inválida, limite de 1 PC, desativação, revogação, modo offline e reconexão.
6. Testar o VST3 no FL Studio com vozes reais, verificando estalos, cortes, clipping, latência e estabilidade.

**Status final: testes DSP automatizados aprovados após correção dos próprios casos de teste; integração de licença no VST3 e validação DAW ainda pendentes.**
