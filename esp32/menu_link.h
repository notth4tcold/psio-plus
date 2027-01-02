// Lado do ESP32 da conversa com o menu (ver ../src/conversa.h). Não depende do Arduino: o rádio e a conta
// entram por fora, e por isso o emulador usa este mesmo arquivo com os dois de mentira.
#pragma once
#include <string>
#include <vector>
#include "conversa.h"

struct Rede {
	std::string nome;
	int         sinal;
	bool        senha;
};

// A conta do RetroAchievements e o que o menu escolhe para os avisos.
struct Conta {
	virtual ~Conta() {}
	virtual int  estado(std::string &nome) = 0; // CV_CONTA_...
	virtual void entrar(const std::string &nome, const std::string &senha) = 0;
	virtual void sair() = 0;
	virtual void aviso(int onde) = 0;           // CV_AVISO_...
	virtual void luz(bool) {}                   // a da placa, que guarda a escolha
	virtual bool luz() { return true; }
};

struct Radio {
	virtual ~Radio() {}
	virtual void procurar() = 0;
	virtual bool achadas(std::vector<Rede> &redes) = 0;             // false enquanto procura
	virtual void conectar(const std::string &rede, const std::string &senha) = 0;
	virtual int  estado(std::string &rede, int &sinal, uint8_t ip[4]) = 0; // CV_SEM_REDE...
	virtual void esquecer() = 0;
};

class MenuLink {
public:
	MenuLink(Radio &radio, Conta &conta) : radio(radio), conta(conta) {}

	static bool e_pedido(const uint8_t *p, int n) { return n > 0 && p[0] == CV_PEDIDO; }

	// Atende um pedido. Devolve os bytes da resposta, ou nada se o pedido chegou estragado.
	std::string atender(const uint8_t *p, int n) {
		if (n < 5 || n != p[3] + 5 || !e_pedido(p, n) || cv_soma(p, n))
			return "";
		std::string pedido((const char *) p, n);
		if (pedido == ultimo) // o menu repetiu porque não ouviu: responde igual, sem fazer de novo
			return resposta;
		std::string d = fazer(p[2], std::string((const char *) p + 4, p[3]));
		if (d.size() > CV_DADOS_MAX)
			d.resize(CV_DADOS_MAX);
		std::string r = { (char) CV_MARCA1, (char) CV_MARCA2, (char) p[1], (char) p[2], (char) d.size() };
		r += d;
		r += (char) cv_soma((const uint8_t *) r.data(), r.size());
		ultimo = pedido;
		return resposta = r;
	}

private:
	Radio            &radio;
	Conta            &conta;
	std::vector<Rede> redes;
	std::string       ultimo, resposta, escolhida, usuario;
	bool              procurando = false;

	std::string fazer(int op, const std::string &d) {
		switch (op) {
			case CV_ESTADO: {
				std::string rede;
				if (!d.empty() && (uint8_t) d[0] <= CV_AVISO_NAO)
					conta.aviso(d[0]);
				if (d.size() > 1)
					conta.luz(d[1]);
				int         sinal = 0;
				uint8_t     ip[4] = {};
				int         e = radio.estado(rede, sinal, ip);
				std::string r = { (char) (CV_VERSAO | (conta.luz() ? 0 : 0x80)), (char) e, (char) sinal };
				r.append((const char *) ip, 4);
				return r + rede.substr(0, CV_REDE_MAX);
			}
			case CV_PROCURAR:
				if (!procurando)
					radio.procurar();
				procurando = true;
				redes.clear();
				return "\1";
			case CV_REDES: {
				if (procurando && radio.achadas(redes)) {
					procurando = false;
					arrumar();
				}
				size_t      i = d.empty() ? 0 : (uint8_t) d[0];
				std::string r = { (char) !procurando, (char) redes.size(), (char) i };
				for (; i < redes.size() && r.size() + 3 + redes[i].nome.size() <= CV_DADOS_MAX; i++) {
					r += (char) redes[i].sinal;
					r += (char) redes[i].senha;
					r += (char) redes[i].nome.size();
					r += redes[i].nome;
				}
				return r;
			}
			case CV_REDE:
				escolhida = d.substr(0, CV_REDE_MAX);
				return "\1";
			case CV_SENHA:
				if (escolhida.empty() || d.size() > CV_SENHA_MAX || (!d.empty() && d.size() < 8))
					return std::string(1, '\0');
				radio.conectar(escolhida, d);
				return "\1";
			case CV_CONTA: {
				std::string nome;
				std::string r(1, (char) conta.estado(nome));
				return r + nome.substr(0, CV_REDE_MAX);
			}
			case CV_USUARIO:
				usuario = d.substr(0, CV_REDE_MAX);
				return "\1";
			case CV_ENTRAR:
				if (usuario.empty() || d.empty() || d.size() > CV_SENHA_MAX)
					return std::string(1, '\0');
				conta.entrar(usuario, d);
				return "\1";
			case CV_SAIR:
				conta.sair();
				return "\1";
			case CV_ESQUECER:
				radio.esquecer();
				return "\1";
		}
		return "";
	}

	// Mais fortes primeiro, sem nomes repetidos nem escondidos; 32 bastam.
	void arrumar() {
		std::vector<Rede> r;
		for (auto &a : redes) {
			size_t i = 0;
			while (i < r.size() && r[i].nome != a.nome)
				i++;
			if (a.nome.empty() || a.nome.size() > CV_REDE_MAX)
				continue;
			if (i == r.size())
				r.push_back(a);
			else if (a.sinal > r[i].sinal)
				r[i] = a;
		}
		for (size_t i = 1; i < r.size(); i++)
			for (size_t j = i; j && r[j].sinal > r[j - 1].sinal; j--)
				std::swap(r[j], r[j - 1]);
		if (r.size() > 32)
			r.resize(32);
		redes = r;
	}
};
