<div align="center">

<img src="../../imagenes/portada.svg" alt="FORMIR. Build it. Print it. Film it. Play it." width="100%" />

# FORMIR

**Um só modelo para peças, filmes e jogos.**

Modele uma peça, corte, teste e salve para imprimir. Isso já funciona, pelo terminal.<br />
Filmes, jogos e IA com esse mesmo modelo estão em desenvolvimento.

<img src="https://img.shields.io/badge/status-em%20desenvolvimento-e5402f?style=flat-square&labelColor=1b1b1d" alt="status: em desenvolvimento" />
<a href="https://github.com/anomalyco/blood"><img src="https://img.shields.io/badge/escrito%20em-Blood%200.0.28-ffcb2e?style=flat-square&labelColor=1b1b1d" alt="escrito em Blood 0.0.28" /></a>
<img src="https://img.shields.io/badge/STL%20%2B%203MF-2b6fd6?style=flat-square" alt="STL + 3MF" />

<sub>[English](../../README.md) · [Español](README_es.md) · **Português (Brasil)** · [简体中文](README_zh.md) · [日本語](README_ja.md)</sub>

<a href="#como-funciona">Como funciona</a> · <a href="#o-que-faz-hoje">Hoje</a> · <a href="#para-onde-vai">O que vem</a> · <a href="#arquitetura">Arquitetura</a> · <a href="#experimente">Experimente</a> · <a href="#traduções">Traduções</a>

</div>

## Como funciona

<img src="../../imagenes/how-it-works.svg" alt="Um perfil vira malha fechada, recebe cortes, é testado com física e salvo em STL ou 3MF" width="100%" />

A peça avança pelo motor e continua sendo uma **malha fechada** em cada etapa. Se uma operação não consegue dar um resultado correto, ela para e diz por quê. Nunca entrega uma peça quebrada.

A física é opcional: você pode ir dos cortes direto para o arquivo.

| Pasta | Conteúdo |
|---|---|
| `motor/` | O motor: formas, cortes, parafusos, bordas e arquivos. Sem interface |
| `simulacion/` | Transforma peças em cenas de física. Abre o MuJoCo só enquanto simula |

## O que faz hoje

<img src="../../imagenes/cuts.svg" alt="Unir, subtrair e intersectar" width="100%" />

- **Formas.** Caixas, cilindros, caixas arredondadas, torneados e perfis 2D com linhas, arcos e furos
- **Cortes.** Une, subtrai e intersecta peças
- **Parafusos.** Furos M2, M2.5, M3 e M4: passante, escareado, cabeça cilíndrica, porca ou inserto
- **Bordas.** Chanfro e arredondamento de arestas retas
- **Referências.** Reencontra a mesma face ou aresta depois de outros cortes e avisa se ela sumiu ou se há dúvida
- **Arquivos.** STL e 3MF, em milímetros
- **Física.** Quedas, colisões, atrito e massa com MuJoCo. Os resultados são estimativas

## Para onde vai

<img src="../../imagenes/roadmap.svg" alt="FORMIR e seus quatro caminhos: peças hoje, filmes, jogos e IA em desenvolvimento" width="100%" />

Hoje, só **Peças** está neste branch. A janela, os arquivos `.glb` para jogos, as tomadas com câmera em movimento e a ponte com o Godot estão sendo feitos nos [pull requests abertos](https://github.com/cyuxSz/FORMIR3D/pulls). As ferramentas de IA que trabalham no mesmo projeto também estão em desenvolvimento.

Os módulos são instalados à parte, para o app continuar leve.

## Arquitetura

<img src="../../imagenes/architecture.svg" alt="Você e uma IA usam os mesmos comandos. Eles chegam a operações gerais que mudam um só projeto, e o que você faz fica salvo nas suas pastas" width="100%" />

Você e uma IA trabalham no mesmo projeto com os **mesmos comandos**. O FORMIR traz operações gerais: modelar, esculpir, pintar, iluminar, animar e colocar som. Ele não tem um módulo para um objeto, um material ou um estilo. Isso é você quem cria, e fica nas **suas pastas** para usar de novo.

<img src="../../imagenes/reuse.svg" alt="Uma frase vira comandos, os comandos viram um modelo, ele é revisado e corrigido, e fica salvo na sua pasta" width="100%" />

A IA confere o trabalho com uma foto e medidas reais, corrige e repete. Quando você gosta do resultado, salva e coloca em outro projeto.

Isto ainda está em construção e não está neste branch. A versão em desenvolvimento já salva peças simples pelo terminal. Falta a IA poder salvá-las e salvar também as texturas.

## Experimente

Ainda não há instalador: é preciso compilar. No Windows, use o Git Bash. Você precisa do LLVM; o `preparar.sh` baixa o [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) e o verifica.

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
./preparar.sh                 # baixa o Blood em ./blood
./construir.sh revisar        # verifica o código
./construir.sh probar         # testes do motor
./construir.sh compilar       # cria ./salida/motor
./salida/motor 13 placa.3mf   # salva uma peça de exemplo (1 a 17)
```

Os testes de física precisam do MuJoCo 4.2.0. Copie `mujoco.dll` do [download oficial](https://github.com/google-deepmind/mujoco/releases) para `simulacion/terceros/` e rode `./construir.sh fisica`.

## Limites

- Chanfros e arredondamentos não seguem curvas
- As medidas dos insertos térmicos dependem do fabricante: confira antes de imprimir
- As peças ainda não foram testadas em uma impressão real

## Traduções

O autor escreve em inglês e espanhol. Este texto foi **traduzido por Claude, uma IA**, e ainda não foi revisado por um falante nativo.

Se algo soar estranho, um pull request é muito bem-vindo. [Como contribuir](../../CONTRIBUIR.md) (em espanhol).

## Licença

Gratuito e com o código à vista. O que você cria é seu e pode ser vendido. O código do motor não pode ser copiado para outro programa nem redistribuído. Veja [LICENCIAS.md](../../LICENCIAS.md) e, para código de terceiros, [AVISOS.md](../../AVISOS.md) (em espanhol).
