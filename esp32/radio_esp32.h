// O rádio de verdade por trás de menu_link.h: procura e troca de rede no ESP32 a pedido do menu do PS1.
// Entra no main.cpp do PS1 Link pelo remendo 0001. Testado só na compilação, nunca num ESP32.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include "esp_wifi.h"
#include "menu_link.h"
#include "live.h"
#include "ra.h"

static volatile bool menu_usa_radio;  // o menu pediu o rádio: a tentativa de conectar ao ligar desiste
static volatile bool menu_conectou;   // rede nova no ar: o loop() liga o que depende dela
static volatile bool menu_ligando = true; // ainda na tentativa de conectar ao ligar

struct RadioEsp32 final : Radio {
    void procurar() override {
        menu_usa_radio = true;
        voltar = WiFi.status() != WL_CONNECTED;
        if (voltar) {                 // tentando conectar, o rádio recusa a busca
            WiFi.setAutoReconnect(false);
            WiFi.disconnect();
        }
        tentativas = 0;
        WiFi.scanDelete();
        WiFi.scanNetworks(true);
    }

    bool achadas(std::vector<Rede> &redes) override {
        int n = WiFi.scanComplete();
        if (n == WIFI_SCAN_RUNNING) return false;
        if (n < 0 && ++tentativas < 5) {
            WiFi.scanNetworks(true);
            return false;
        }
        redes.clear();
        for (int i = 0; i < n; i++)
            redes.push_back({WiFi.SSID(i).c_str(), (int)WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
        WiFi.scanDelete();
        if (voltar && !tentando) retomar();
        return true;
    }

    void conectar(const std::string &nova, const std::string &senha) override {
        menu_usa_radio = true;
        if (!tentando) esp_wifi_get_config(WIFI_IF_STA, &antiga);
        WiFi.setAutoReconnect(false);
        WiFi.disconnect();
        delay(100);
        rede = nova;
        chave = senha;
        repetiu = false;
        resultado = CV_CONECTANDO;
        tentando = true;
        comecar();
    }

    int estado(std::string &nome, int &sinal, uint8_t ip[4]) override {
        if (tentando) julgar();
        if (tentando || (resultado > CV_CONECTADO && millis() - fim < 8000)) {
            nome = rede;
            return resultado;
        }
        wifi_config_t c = {};
        esp_wifi_get_config(WIFI_IF_STA, &c);
        nome.assign((const char *)c.sta.ssid, strnlen((const char *)c.sta.ssid, sizeof c.sta.ssid));
        if (WiFi.status() == WL_CONNECTED) {
            IPAddress meu = WiFi.localIP();
            for (int i = 0; i < 4; i++) ip[i] = meu[i];
            sinal = WiFi.RSSI();
            return CV_CONECTADO;
        }
        return nome.empty() ? CV_SEM_REDE : menu_ligando ? CV_CONECTANDO : CV_NAO_ACHOU;
    }

    void esquecer() override {
        menu_usa_radio = true;
        tentando = voltar = false;
        resultado = CV_SEM_REDE;
        WiFi.setAutoReconnect(false);
        WiFi.disconnect();
        wifi_config_t nada = {};
        esp_wifi_set_config(WIFI_IF_STA, &nada);   // vai para a memória da placa, no lugar da rede e da senha
        antiga = nada;
        Preferences prefs;
        prefs.begin("wifi", false);
        prefs.remove("ap");
        prefs.end();
    }

    void caiu(uint8_t porque) { motivo = porque; }

private:
    wifi_config_t    antiga = {};
    std::string      rede, chave;
    volatile uint8_t motivo = 0;
    bool             tentando = false, repetiu = false, voltar = false;
    int              resultado = CV_SEM_REDE, tentativas = 0;
    uint32_t         inicio = 0, fim = 0;

    void comecar() {
        motivo = 0;
        inicio = millis();
        WiFi.persistent(true);
        WiFi.begin(rede.c_str(), chave.empty() ? nullptr : chave.c_str());
    }

    void julgar() {
        bool ligado = WiFi.status() == WL_CONNECTED;
        if (!ligado && !motivo && millis() - inicio < 20000) return;
        if (!ligado && motivo && !repetiu) {   // a primeira recusa pode ser passageira
            repetiu = true;
            comecar();
            return;
        }
        switch (ligado ? 0 : motivo) {
            case WIFI_REASON_AUTH_EXPIRE:
            case WIFI_REASON_MIC_FAILURE:
            case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
            case WIFI_REASON_AUTH_FAIL:
            case WIFI_REASON_HANDSHAKE_TIMEOUT: resultado = CV_SENHA_ERRADA; break;
            case WIFI_REASON_NO_AP_FOUND: resultado = CV_NAO_ACHOU; break;
            default: resultado = ligado ? CV_CONECTADO : CV_FALHOU;
        }
        tentando = false;
        fim = millis();
        chave.clear();
        if (ligado) {
            WiFi.setAutoReconnect(true);
            menu_conectou = true;
        } else {                               // volta à rede de antes
            WiFi.disconnect();
            esp_wifi_set_config(WIFI_IF_STA, &antiga);
            retomar();
        }
    }

    void retomar() {
        wifi_config_t c = {};
        esp_wifi_get_config(WIFI_IF_STA, &c);
        WiFi.setAutoReconnect(true);
        if (c.sta.ssid[0]) esp_wifi_connect();
    }
};

// A conta: quem fala com o site é o loop(), em ra_menu_loop() (ra.cpp), para o menu não ficar sem resposta.
struct ContaEsp32 final : Conta {
    int  estado(std::string &nome) override { return ra_menu_state(nome); }
    void entrar(const std::string &nome, const std::string &senha) override { ra_menu_login(nome, senha); }
    void sair() override { ra_menu_logout(); }
    void aviso(int onde) override { live_popup_place(onde); }
    void luz(bool on) override { light_set(on); }
    bool luz() override { return light_on; }
};
