// Nuvio+ 1.0.14 (29 Nov 2026): Watch Together with the family, seasonal home
// row, autoplay that finds sources on every profile; reminders in More options,
// thumbnail scrubbing (.tpk, Android), Continue Watching badges like regular
// Nuvio, a simpler TV player row, sharper trailers, no grey posters on Samsung. Compact card (no previews).
// Settings › About › What's new reopens it.
static const NovItem ITENS_B114[] = {
  { .grupo = "Destaques", .icone = "aj_users", .nome = "Assistir juntos",
    .frase = "Quando alguém da família estiver assistindo, aperte Juntar-se no cartão dele em Família assistindo e vejam sincronizados.", .linhas = 5 },
  { .icone = "aj_sparkles", .nome = "Reações",
    .frase = "Assistindo juntos, aperte para cima e mande um emoji que sobe na tela de todas as TVs.", .linhas = 4 },
  { .icone = "aj_clapperboard", .nome = "Miniaturas ao avançar",
    .frase = "Ao avançar ou voltar, uma fita de miniaturas mostra a cena a cada 10 segundos, feitas na própria TV, sem chave do Seekr.", .linhas = 5,
    .plataformas = NOV_TPK | NOV_ANDROID | NOV_OUTRAS },
  { .icone = "aj_users", .nome = "Família em todas as TVs",
    .frase = "Um perfil que compartilha com a família em uma TV agora aparece em Família assistindo em todas as TVs.", .linhas = 4 },
  { .icone = "aj_calendar", .nome = "Fileira da temporada",
    .frase = "Favoritos de Natal até 26 de dezembro e filmes para o Halloween em outubro, logo abaixo de Continuar assistindo.", .linhas = 5 },
  { .grupo = "Mais novidades", .icone = "aj_bell", .nome = "Lembretes em Mais opções",
    .frase = "Lembrar-me e Remover lembrete agora ficam em Mais opções no título, e os botões mantêm a mesma forma.", .linhas = 4 },
  { .icone = "aj_tag", .nome = "Selos de Continuar assistindo",
    .frase = "Os selos dos cartões em Continuar assistindo agora seguem o Nuvio original, em negrito, com Novo episódio em azul e Nova temporada em laranja.", .linhas = 5 },
  { .icone = "aj_tv-minimal-play", .nome = "Controles do player mais simples",
    .frase = "No player da TV, os botões agora ficam embaixo da barra, como no Nuvio original, e os extras foram para Mais opções.", .linhas = 5 },
  { .grupo = "Correções", .icone = "aj_list-video", .nome = "Reprodução automática",
    .frase = "Nos outros perfis, a reprodução automática não diz mais que não há fontes quando elas existem.", .linhas = 4 },
  { .icone = "aj_circle-play", .nome = "Próximo episódio certo",
    .frase = "Uma série vista há pouco vai para a frente de Continuar assistindo, e Reproduzir na página dela toca o próximo episódio.", .linhas = 5 },
  { .icone = "aj_film", .nome = "Trailers da Apple TV+",
    .frase = "Os originais da Apple TV+ agora mostram o trailer pelo YouTube.", .linhas = 3 },
  { .icone = "aj_monitor-play", .nome = "Trailers em alta qualidade",
    .frase = "Os trailers do YouTube tocam na melhor qualidade disponível, até 1080p, em vez de cair para 360p.", .linhas = 4 },
  { .icone = "aj_images", .nome = "Pôsteres sem cinza",
    .frase = "Pôsteres, Continuar assistindo, Família e coleções já vistos aparecem na hora ao rolar, sair de um título ou reabrir o app.", .linhas = 5,
    .plataformas = NOV_TPK | NOV_ANDROID | NOV_OUTRAS },
  { .icone = "aj_layers", .nome = "Títulos com o mesmo nome",
    .frase = "Títulos com o nome de outro não se misturam mais, e fontes do episódio errado param sem salvar o progresso.", .linhas = 5 },
};
static const int ARTES_B114[] = { 4, 9, 2, 0 };
static const NovConteudo NOV_ATUAL = {
  .versao = "Nuvio+ 1.0.14", .arquivo = "novidades-better-114.txt",
  .subtitulo = NULL,
  .itens = ITENS_B114, .nItens = (int)(sizeof ITENS_B114 / sizeof *ITENS_B114),
  .cenas = NULL, .nCenas = 0,
  .artes = ARTES_B114, .nArtes = 4,
};
