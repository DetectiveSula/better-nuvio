// Nuvio+ 1.0.14 (29 Nov 2026): Watch Together with the family, seasonal home
// row, autoplay that finds sources on every profile. Compact card (no
// previews). Settings › About › What's new reopens it.
static const NovItem ITENS_B114[] = {
  { .grupo = "Destaques", .icone = "aj_users", .nome = "Assistir juntos",
    .frase = "Quando alguém da família estiver assistindo, aperte Juntar-se no cartão dele em Família assistindo e vejam sincronizados.", .linhas = 5 },
  { .icone = "aj_sparkles", .nome = "Reações",
    .frase = "Assistindo juntos, aperte para cima e mande um emoji que sobe na tela de todas as TVs.", .linhas = 4 },
  { .icone = "aj_calendar", .nome = "Fileira da temporada",
    .frase = "Favoritos de Natal até 26 de dezembro e filmes para o Halloween em outubro, logo abaixo de Continuar assistindo.", .linhas = 5 },
  { .grupo = "Correções", .icone = "aj_list-video", .nome = "Reprodução automática",
    .frase = "Nos outros perfis, a reprodução automática não diz mais que não há fontes quando elas existem.", .linhas = 4 },
  { .icone = "aj_film", .nome = "Trailers da Apple TV+",
    .frase = "Os originais da Apple TV+ agora mostram o trailer pelo YouTube.", .linhas = 3 },
};
static const int ARTES_B114[] = { 4, 9, 2, 0 };
static const NovConteudo NOV_ATUAL = {
  .versao = "Nuvio+ 1.0.14", .arquivo = "novidades-better-114.txt",
  .subtitulo = NULL,
  .itens = ITENS_B114, .nItens = (int)(sizeof ITENS_B114 / sizeof *ITENS_B114),
  .cenas = NULL, .nCenas = 0,
  .artes = ARTES_B114, .nArtes = 4,
};
