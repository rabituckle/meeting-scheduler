import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashMap;
import java.util.Map;

/**
 * Thread-safe TCP socket client implementing newline-delimited JSON framing
 * matching the C Meeting Scheduler server (common/framing.c & common/protocol_json.c).
 */
public class NetworkClient {

    public static final class Response {
        public final String type;
        public final int reqId;
        public final int code;
        public final Map<String, Object> data;

        public Response(String type, int reqId, int code, Map<String, Object> data) {
            this.type = type;
            this.reqId = reqId;
            this.code = code;
            this.data = data != null ? data : new LinkedHashMap<>();
        }

        public boolean isOk() {
            return code == Protocol.CODE_OK;
        }

        public String getErrorMessage() {
            String msg = JsonUtil.getString(data, "msg", null);
            if (msg != null && !msg.isEmpty()) {
                return msg + " (code " + code + ")";
            }
            return Protocol.describeCode(code) + " (code " + code + ")";
        }
    }

    private Socket socket;
    private BufferedReader reader;
    private OutputStream output;
    private String host;
    private int port;
    private int nextReqId = 1;

    public synchronized void connect(String host, int port) throws IOException {
        disconnect();
        Socket s = new Socket();
        s.connect(new InetSocketAddress(host, port), Protocol.CONNECT_TIMEOUT_MS);
        s.setSoTimeout(Protocol.READ_TIMEOUT_MS);
        s.setTcpNoDelay(true);

        this.socket = s;
        this.reader = new BufferedReader(new InputStreamReader(s.getInputStream(), StandardCharsets.UTF_8));
        this.output = s.getOutputStream();
        this.host = host;
        this.port = port;
        this.nextReqId = 1;
    }

    public synchronized boolean isConnected() {
        return socket != null && socket.isConnected() && !socket.isClosed();
    }

    public synchronized String getEndpoint() {
        return (host != null ? host : Protocol.DEFAULT_HOST) + ":" + (port > 0 ? port : Protocol.DEFAULT_PORT);
    }

    public synchronized Response sendRequest(String type, Map<String, Object> data) throws IOException {
        if (!isConnected()) {
            throw new IOException("Not connected to server.");
        }

        int reqId = nextReqId++;
        Map<String, Object> envelope = new LinkedHashMap<>();
        envelope.put("type", type);
        envelope.put("req_id", reqId);
        envelope.put("data", data != null ? data : new LinkedHashMap<String, Object>());

        String json = JsonUtil.stringify(envelope);
        byte[] payload = json.getBytes(StandardCharsets.UTF_8);

        if (payload.length > Protocol.MAX_REQ_LINE) {
            throw new IOException("Request exceeds maximum size (" + Protocol.MAX_REQ_LINE + " bytes).");
        }

        try {
            output.write(payload);
            output.write('\n');
            output.flush();

            String line = reader.readLine();
            if (line == null) {
                disconnect();
                throw new IOException("Server closed the connection.");
            }
            if (line.getBytes(StandardCharsets.UTF_8).length > Protocol.MAX_RESP_LINE) {
                throw new IOException("Server response exceeded maximum allowed length.");
            }

            Map<String, Object> respMap = JsonUtil.parseObject(line);
            String respType = JsonUtil.getString(respMap, "type", "");
            int respReqId = JsonUtil.getInt(respMap, "req_id", -1);
            int code = JsonUtil.getInt(respMap, "code", Protocol.CODE_INTERNAL_ERROR);
            Map<String, Object> respData = JsonUtil.getObject(respMap, "data");

            if (respReqId != reqId) {
                throw new IOException("Protocol mismatch: expected req_id " + reqId + ", got " + respReqId);
            }

            return new Response(respType, respReqId, code, respData);
        } catch (IOException e) {
            disconnect();
            throw e;
        } catch (IllegalArgumentException e) {
            throw new IOException("Invalid JSON received from server: " + e.getMessage(), e);
        }
    }

    public synchronized void disconnect() {
        if (socket != null) {
            try {
                socket.close();
            } catch (IOException ignored) {
            }
        }
        socket = null;
        reader = null;
        output = null;
    }
}
