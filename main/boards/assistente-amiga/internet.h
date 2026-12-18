#ifndef _ASSISTENTE_INTERNET_H_
#define _ASSISTENTE_INTERNET_H_

// Ferramentas que dão à IA acesso à internet, sem chave de API nem conta:
//  - self.internet.clima       previsão do tempo (Open-Meteo)
//  - self.internet.noticias    manchetes e notícias de um assunto (Google Notícias, RSS)
//  - self.internet.pesquisar   fatos e acontecimentos (Wikipédia + Google Notícias)
//  - self.internet.cotacao     câmbio em reais (open.er-api.com)
//  - self.odonto.preco_remedio preço máximo oficial de remédios em SP (tabela CMED, ramo "precos")

namespace assistente {

void RegistrarFerramentasInternet();

}  // namespace assistente

#endif
