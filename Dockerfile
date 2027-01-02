FROM caddy:2.11.9-alpine
# a imagem oficial dá ao caddy a permissão de porta baixa, que aqui não é usada
RUN setcap -r /usr/bin/caddy && mkdir -p /data/caddy && chown -R nobody /data
COPY Caddyfile /etc/caddy/Caddyfile
COPY saida/site /srv
USER nobody
