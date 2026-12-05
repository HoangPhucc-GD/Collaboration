FROM python:3.12-slim
WORKDIR /app
COPY collab_server.py .
# the database lives in /data: mount a persistent disk there or it is lost on restart
RUN mkdir /data && chown nobody /data
ENV HOST=0.0.0.0 PORT=8787 COLLAB_DB=/data/collab.db
VOLUME /data
EXPOSE 8787
USER nobody
CMD ["python", "collab_server.py"]
