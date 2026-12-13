# Estruturas de dados e técnicas utilizadas

O vídeo (yuv420p, 3840 × 2160, 300 frames) está armazenado numa **árvore B+ em disco**
de ordem 100: o arquivo `arquivo.dat` é uma sequência de nós de tamanho fixo, e cada item
das folhas guarda um pedaço de 1024 bytes do vídeo, identificado por uma chave sequencial
(0, 1, 2, …). Como as chaves não têm buracos, a recuperação (`recuperar.c`) busca as chaves
em ordem com a função de busca da árvore e concatena os bytes até a primeira chave
inexistente, que marca o fim do vídeo. A árvore é aberta somente para leitura, para que
nenhum erro altere o arquivo original. Um frame ocupa 12.441.600 bytes, ou seja,
exatamente 12.150 chaves, então o frame N corresponde às chaves de N × 12.150 até
N × 12.150 + 12.149. Com essa relação o player SDL monta qualquer frame, para frente, para
trás ou com saltos, buscando direto na árvore, sem passar por um arquivo `.yuv`
intermediário.

Buscar as 12.150 chaves de um frame de forma independente levava cerca de 300 ms, porque
cada busca desce quatro níveis da árvore e lê um nó inteiro de 104 KB do disco em cada
nível. Usamos duas técnicas para atingir os 30 fps. A primeira aproveita a **localidade
das chaves**: chaves consecutivas ficam na mesma folha (cerca de 51 por folha), então o
player guarda a última folha lida e só desce a árvore de novo quando a chave procurada sai
dela. A segunda é uma **tabela de dispersão com encadeamento separado**, cuja chave é o
número do nó no arquivo e cuja função de dispersão é `número mod 2053`. Ela mantém em
memória os 1.429 nós internos (cerca de 149 MB), de modo que só as folhas são lidas do
disco. A tabela devolve ponteiros para os nós guardados, evitando copiar 104 KB a cada
passo da descida. Com isso, a montagem de um frame caiu para cerca de 15 a 18 ms. Como
funcionalidades extras, o player permite pausar, avançar e retroceder (por segundo ou
frame a frame), reproduzir de trás para frente, alterar a taxa de quadros durante a
execução, inverter a imagem na vertical e na horizontal e aplicar filtros (tons de cinza,
negativo e sépia) diretamente nos planos Y, U e V do frame.
