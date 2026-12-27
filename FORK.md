# Fork: ShadowOfTheColossusPC-PS4-HUD

Fork independente de `GenissonEmilio/ShadowOfTheColossusPC` mantido em
`mattewwfront/ShadowOfTheColossusPC-PS4-HUD`. O foco é Linux (CachyOS).

## HUD PS4

- Abra o menu do port com **F1** (ou **Select/Back** duas vezes no controle).
- Vá em **Tela e som → HUD → Estilo do HUD**.
- Escolha **Remake de PS4** (padrão) ou **Original**.
- A opção também é salva em `celosia_settings.cfg` (`hud_style=1` para PS4,
  `hud_style=0` para Original) e pode ser forçada por ambiente:
  `SOTC_HUD_STYLE=ps4 ./celosia run` ou `SOTC_HUD_STYLE=original ./celosia run`.

O HUD PS4 desenha a barra de vida (vermelha, canto inferior direito) e o
medidor de agarre (amarelo, círculo com cauda acima da vida) a partir dos
valores reais do jogo (`0x011E3EE4` vida, `0x011E3EE0` agarre e máximos em
`_gameFWorkChk`). Cada barra tem um medalhão de leão na ponta esquerda.
Enquanto a força do ataque carregado cresce (estocada
carregada, puxada do arco e salto carregado), uma luz branca enche o círculo
a partir do centro e pulsa quando atinge o máximo, como no jogo original
(`0x011E3EE8`, força de ataque de 0 a 100). Quando o colosso morre, essa luz
escoa até sumir em cerca de 1,5 s, mesmo que o jogo pare de atualizar a força.
A vida do colosso aparece no topo central (`0x01466B90`, 0 a 1, e
`0x01466B98`, alvo da barra) e desce a cada golpe. Com o HUD PS4 ativo, o script
original `playerlifebar_script`
(`0x013F93D8`) é ignorado para não sobrepor os dois HUDs. Ícone da arma, menus e
mira continuam originais. A opção Original restaura o HUD
do jogo sem alterações.

## Build no CachyOS (sem Docker)

Dependências (uma vez):

```sh
sudo pacman -S --needed cmake ninja clang lld pkgconf libarchive ffmpeg glfw-x11
```

Para compilar o runtime, o recompilador e deixar o runner pronto para o seu
disco (o ISO não é incluído no repositório):

```sh
./celosia setup --iso /caminho/para/ShadowOfTheColossus.iso
./celosia run
```

O build usa `CELOSIA_JOBS=2` por padrão para não passar de 50% dos recursos do
PC. Depois de mudar apenas o runtime/overrides, `./celosia build` recompila o
runner; o primeiro `setup` extrai o disco e gera o código do jogo localmente.

## Acompanhar o upstream sem perder nossas mudanças

O remoto `origin` aponta para o nosso fork e `upstream` para
`GenissonEmilio/ShadowOfTheColossusPC`. O envio ao upstream está bloqueado
localmente (`no_push`).

```sh
tools/fork/sync-upstream.sh
git push origin main   # somente no nosso fork
```

O script busca `upstream/main` e faz merge na `main` local. Nossos commits
permanecem; conflitos, se houver, são resolvidos localmente (o `rerere` está
ativo para reaproveitar resoluções). Nada é enviado ao repositório original.

## Release portátil

A Release `ps4-hud-v1.0.0` traz o pacote
`ShadowOfTheColossusPC-PS4-HUD-linux-x86_64.tar.gz` (somente código-fonte do
fork, sem ISO nem código do jogo). Para usar:

1. Extraia o pacote.
2. Coloque a ISO USA (SCUS-97472) e o save `.ps2` na mesma pasta.
3. Rode `./jogar.sh`. Na primeira vez ele extrai a ISO, compila e inicia o
   jogo; depois abre direto. O save da pasta vira o cartão do slot 1.

As Releases ficam somente no nosso fork: `mattewwfront/ShadowOfTheColossusPC-PS4-HUD`.
