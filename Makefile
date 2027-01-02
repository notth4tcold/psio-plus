.DEFAULT_GOAL := up
COMPOSE = docker compose

.PHONY: site up down validate logs status

# copia as páginas e o menu para saida/site; na primeira vez também compila o programa da placa
site:
	python3 esp32/instalar.py --so-montar

up: site
	$(COMPOSE) up --build --wait

down:
	$(COMPOSE) down

validate:
	$(COMPOSE) config --quiet
	$(COMPOSE) exec -T site caddy validate --config /etc/caddy/Caddyfile --adapter caddyfile
	$(COMPOSE) exec -T site wget -q -O /dev/null http://127.0.0.1:8080/versoes.json
	$(COMPOSE) ps

logs:
	$(COMPOSE) logs --follow

status:
	$(COMPOSE) ps
