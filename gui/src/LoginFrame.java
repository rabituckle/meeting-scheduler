import java.awt.BorderLayout;
import java.awt.Color;
import java.awt.Dimension;
import java.awt.FlowLayout;
import java.awt.GridBagConstraints;
import java.awt.GridBagLayout;
import java.awt.Insets;
import java.awt.event.WindowAdapter;
import java.awt.event.WindowEvent;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashMap;
import java.util.Map;
import javax.swing.BorderFactory;
import javax.swing.JButton;
import javax.swing.JComboBox;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JPasswordField;
import javax.swing.JTabbedPane;
import javax.swing.JTextField;
import javax.swing.SwingWorker;

/**
 * Entry window handling TCP Server endpoint configuration, Login, and Registration.
 * Automatically branches into StudentFrame or TeacherFrame based on server-authenticated role.
 */
public class LoginFrame extends JFrame {

    private final NetworkClient client;
    private String connectedHost;
    private int connectedPort;

    private final JTextField hostField;
    private final JTextField portField;
    private final JLabel connStatusLabel;

    private final JTabbedPane tabs;

    // Login tab fields
    private final JTextField loginUserField;
    private final JPasswordField loginPassField;
    private final JButton loginBtn;

    // Register tab fields
    private final JTextField regNameField;
    private final JTextField regUserField;
    private final JPasswordField regPassField;
    private final JComboBox<String> regRoleBox;
    private final JButton registerBtn;

    private final JLabel statusLabel;

    public LoginFrame(String initialHost, int initialPort) {
        super("Meeting Scheduler — Sign In");
        this.client = new NetworkClient();
        this.connectedHost = null;
        this.connectedPort = -1;

        setDefaultCloseOperation(JFrame.DISPOSE_ON_CLOSE);
        setSize(480, 520);
        setMinimumSize(new Dimension(450, 490));
        setLocationRelativeTo(null);
        getContentPane().setBackground(UiStyle.BG_LIGHT);
        setLayout(new BorderLayout(0, 0));

        // Header banner
        JPanel header = new JPanel(new BorderLayout());
        header.setBackground(UiStyle.PRIMARY);
        header.setBorder(BorderFactory.createEmptyBorder(18, 22, 16, 22));

        JLabel title = new JLabel("Meeting Scheduler");
        title.setFont(UiStyle.FONT_TITLE);
        title.setForeground(Color.WHITE);

        JLabel subtitle = new JLabel("Student & Teacher Appointment System (TCP/JSON)");
        subtitle.setFont(UiStyle.FONT_SMALL);
        subtitle.setForeground(new Color(255, 220, 220));

        header.add(title, BorderLayout.NORTH);
        header.add(subtitle, BorderLayout.SOUTH);
        add(header, BorderLayout.NORTH);

        // Main center container
        JPanel center = new JPanel(new BorderLayout(0, 12));
        center.setBackground(UiStyle.BG_LIGHT);
        center.setBorder(BorderFactory.createEmptyBorder(14, 18, 12, 18));

        // Server connection card
        JPanel serverCard = new JPanel(new GridBagLayout());
        serverCard.setBackground(UiStyle.CARD_BG);
        serverCard.setBorder(UiStyle.cardBorder("Server Connection"));

        GridBagConstraints sc = new GridBagConstraints();
        sc.insets = new Insets(4, 5, 4, 5);
        sc.fill = GridBagConstraints.HORIZONTAL;

        hostField = UiStyle.textField(14);
        hostField.setText(initialHost);
        portField = UiStyle.textField(6);
        portField.setText(String.valueOf(initialPort));

        JButton testConnBtn = UiStyle.secondaryButton("Test");
        connStatusLabel = new JLabel("Not connected");
        connStatusLabel.setFont(UiStyle.FONT_SMALL);
        connStatusLabel.setForeground(UiStyle.TEXT_MUTED);

        sc.gridx = 0; sc.gridy = 0; sc.weightx = 0;
        serverCard.add(new JLabel("Host / IP:"), sc);
        sc.gridx = 1; sc.weightx = 1.0;
        serverCard.add(hostField, sc);
        sc.gridx = 2; sc.weightx = 0;
        serverCard.add(new JLabel("Port:"), sc);
        sc.gridx = 3; sc.weightx = 0.3;
        serverCard.add(portField, sc);
        sc.gridx = 4; sc.weightx = 0;
        serverCard.add(testConnBtn, sc);

        sc.gridx = 0; sc.gridy = 1; sc.gridwidth = 5; sc.weightx = 1.0;
        serverCard.add(connStatusLabel, sc);

        center.add(serverCard, BorderLayout.NORTH);

        // Tabs for Login & Register
        tabs = new JTabbedPane();
        tabs.setFont(UiStyle.FONT_BOLD);

        // --- LOGIN PANEL ---
        JPanel loginPanel = new JPanel(new GridBagLayout());
        loginPanel.setBackground(UiStyle.CARD_BG);
        loginPanel.setBorder(BorderFactory.createEmptyBorder(16, 20, 16, 20));

        loginUserField = UiStyle.textField(20);
        loginPassField = new JPasswordField(20);
        loginPassField.setFont(UiStyle.FONT_BODY);
        loginPassField.setPreferredSize(new Dimension(loginPassField.getPreferredSize().width, 32));
        loginBtn = UiStyle.primaryButton("Login");

        GridBagConstraints lc = new GridBagConstraints();
        lc.insets = new Insets(6, 4, 6, 4);
        lc.fill = GridBagConstraints.HORIZONTAL;

        lc.gridx = 0; lc.gridy = 0; lc.weightx = 0;
        loginPanel.add(new JLabel("Username:"), lc);
        lc.gridx = 1; lc.weightx = 1.0;
        loginPanel.add(loginUserField, lc);

        lc.gridx = 0; lc.gridy = 1; lc.weightx = 0;
        loginPanel.add(new JLabel("Password:"), lc);
        lc.gridx = 1; lc.weightx = 1.0;
        loginPanel.add(loginPassField, lc);

        JPanel loginBtnRow = new JPanel(new FlowLayout(FlowLayout.RIGHT, 0, 6));
        loginBtnRow.setBackground(UiStyle.CARD_BG);
        loginBtnRow.add(loginBtn);
        lc.gridx = 0; lc.gridy = 2; lc.gridwidth = 2;
        loginPanel.add(loginBtnRow, lc);

        tabs.addTab("Login", loginPanel);

        // --- REGISTER PANEL ---
        JPanel regPanel = new JPanel(new GridBagLayout());
        regPanel.setBackground(UiStyle.CARD_BG);
        regPanel.setBorder(BorderFactory.createEmptyBorder(12, 20, 12, 20));

        regNameField = UiStyle.textField(20);
        regUserField = UiStyle.textField(20);
        regPassField = new JPasswordField(20);
        regPassField.setFont(UiStyle.FONT_BODY);
        regPassField.setPreferredSize(new Dimension(regPassField.getPreferredSize().width, 32));
        regRoleBox = new JComboBox<>(new String[]{"student", "teacher"});
        regRoleBox.setFont(UiStyle.FONT_BODY);
        registerBtn = UiStyle.accentButton("Create Account");

        GridBagConstraints rc = new GridBagConstraints();
        rc.insets = new Insets(5, 4, 5, 4);
        rc.fill = GridBagConstraints.HORIZONTAL;

        rc.gridx = 0; rc.gridy = 0; rc.weightx = 0;
        regPanel.add(new JLabel("Full Name:"), rc);
        rc.gridx = 1; rc.weightx = 1.0;
        regPanel.add(regNameField, rc);

        rc.gridx = 0; rc.gridy = 1; rc.weightx = 0;
        regPanel.add(new JLabel("Username:"), rc);
        rc.gridx = 1; rc.weightx = 1.0;
        regPanel.add(regUserField, rc);

        rc.gridx = 0; rc.gridy = 2; rc.weightx = 0;
        regPanel.add(new JLabel("Password:"), rc);
        rc.gridx = 1; rc.weightx = 1.0;
        regPanel.add(regPassField, rc);

        rc.gridx = 0; rc.gridy = 3; rc.weightx = 0;
        regPanel.add(new JLabel("Role:"), rc);
        rc.gridx = 1; rc.weightx = 1.0;
        regPanel.add(regRoleBox, rc);

        JLabel hintLabel = new JLabel("Username: 3-32 chars (A-Z, 0-9, _, .) | Password: 6-64 chars");
        hintLabel.setFont(UiStyle.FONT_SMALL);
        hintLabel.setForeground(UiStyle.TEXT_MUTED);
        rc.gridx = 0; rc.gridy = 4; rc.gridwidth = 2;
        regPanel.add(hintLabel, rc);

        JPanel regBtnRow = new JPanel(new FlowLayout(FlowLayout.RIGHT, 0, 4));
        regBtnRow.setBackground(UiStyle.CARD_BG);
        regBtnRow.add(registerBtn);
        rc.gridx = 0; rc.gridy = 5; rc.gridwidth = 2;
        regPanel.add(regBtnRow, rc);

        tabs.addTab("Register", regPanel);

        center.add(tabs, BorderLayout.CENTER);
        add(center, BorderLayout.CENTER);

        // Bottom status bar
        statusLabel = new JLabel("Enter server IP/port and sign in.");
        add(UiStyle.createStatusBar(statusLabel, initialHost + ":" + initialPort), BorderLayout.SOUTH);

        // Events
        testConnBtn.addActionListener(e -> testConnection());
        loginBtn.addActionListener(e -> performLogin());
        loginPassField.addActionListener(e -> performLogin());
        registerBtn.addActionListener(e -> performRegister());
        regPassField.addActionListener(e -> performRegister());

        addWindowListener(new WindowAdapter() {
            @Override
            public void windowClosing(WindowEvent e) {
                client.disconnect();
            }
        });
    }

    private String parseHost() {
        String host = hostField.getText().trim();
        if (host.isEmpty()) {
            UiStyle.showError(this, "Server Host / IP cannot be empty.");
            return null;
        }
        return host;
    }

    private Integer parsePort() {
        try {
            int port = Integer.parseInt(portField.getText().trim());
            if (port < 1 || port > 65535) {
                throw new NumberFormatException();
            }
            return port;
        } catch (NumberFormatException e) {
            UiStyle.showError(this, "Port must be an integer between 1 and 65535.");
            return null;
        }
    }

    private void ensureConnected(String host, int port) throws IOException {
        if (!client.isConnected() || !host.equals(connectedHost) || port != connectedPort) {
            client.connect(host, port);
            connectedHost = host;
            connectedPort = port;
        }
    }

    private void setBusy(boolean busy, String status) {
        loginBtn.setEnabled(!busy);
        registerBtn.setEnabled(!busy);
        statusLabel.setText(status);
    }

    private void testConnection() {
        String host = parseHost();
        Integer port = parsePort();
        if (host == null || port == null) return;

        setBusy(true, "Connecting to " + host + ":" + port + "...");
        new SwingWorker<Void, Void>() {
            private Exception error;

            @Override
            protected Void doInBackground() {
                try {
                    ensureConnected(host, port);
                } catch (Exception ex) {
                    error = ex;
                }
                return null;
            }

            @Override
            protected void done() {
                setBusy(false, error == null ? "Connected to " + host + ":" + port : "Connection failed.");
                if (error == null) {
                    connStatusLabel.setText("Connected to " + host + ":" + port);
                    connStatusLabel.setForeground(UiStyle.SUCCESS);
                } else {
                    connStatusLabel.setText("Failed: " + error.getMessage());
                    connStatusLabel.setForeground(UiStyle.DANGER);
                    UiStyle.showError(LoginFrame.this, "Cannot connect to " + host + ":" + port + "\n" + error.getMessage());
                }
            }
        }.execute();
    }

    private void performLogin() {
        String host = parseHost();
        Integer port = parsePort();
        if (host == null || port == null) return;

        String username = loginUserField.getText().trim();
        String password = new String(loginPassField.getPassword());

        if (!isValidUsername(username)) {
            UiStyle.showError(this, "Username must be 3-32 characters (letters, digits, '_', '.').");
            return;
        }
        if (password.length() < Protocol.PASSWORD_MIN || password.length() > Protocol.PASSWORD_MAX) {
            UiStyle.showError(this, "Password must be 6-64 characters.");
            return;
        }

        setBusy(true, "Signing in...");
        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    ensureConnected(host, port);
                    Map<String, Object> data = new LinkedHashMap<>();
                    data.put("username", username);
                    data.put("password", password);
                    return client.sendRequest("LOGIN", data);
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                setBusy(false, "Ready.");
                if (error != null) {
                    connStatusLabel.setText("Disconnected: " + error.getMessage());
                    connStatusLabel.setForeground(UiStyle.DANGER);
                    UiStyle.showError(LoginFrame.this, "Connection error:\n" + error.getMessage());
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(LoginFrame.this, "Login failed: " + resp.getErrorMessage());
                        return;
                    }

                    long userId = JsonUtil.getLong(resp.data, "user_id", 0);
                    String respUsername = JsonUtil.getString(resp.data, "username", username);
                    String displayName = JsonUtil.getString(resp.data, "name", respUsername);
                    String role = JsonUtil.getString(resp.data, "role", "");

                    // Hand off active socket connection to the role-specific dashboard
                    dispose();
                    if ("student".equals(role)) {
                        StudentFrame frame = new StudentFrame(client, host, port, userId, respUsername, displayName);
                        frame.setVisible(true);
                    } else if ("teacher".equals(role)) {
                        TeacherFrame frame = new TeacherFrame(client, host, port, userId, respUsername, displayName);
                        frame.setVisible(true);
                    } else {
                        client.disconnect();
                        UiStyle.showError(null, "Unknown role returned by server: " + role);
                        new LoginFrame(host, port).setVisible(true);
                    }
                } catch (Exception ex) {
                    UiStyle.showError(LoginFrame.this, "Unexpected error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void performRegister() {
        String host = parseHost();
        Integer port = parsePort();
        if (host == null || port == null) return;

        String name = regNameField.getText().trim();
        String username = regUserField.getText().trim();
        String password = new String(regPassField.getPassword());
        String role = (String) regRoleBox.getSelectedItem();

        if (name.isEmpty() || name.getBytes(StandardCharsets.UTF_8).length > Protocol.DISPLAY_NAME_MAX) {
            UiStyle.showError(this, "Full name must be 1-100 bytes.");
            return;
        }
        if (!isValidUsername(username)) {
            UiStyle.showError(this, "Username must be 3-32 characters (letters, digits, '_', '.').");
            return;
        }
        if (password.length() < Protocol.PASSWORD_MIN || password.length() > Protocol.PASSWORD_MAX) {
            UiStyle.showError(this, "Password must be 6-64 characters.");
            return;
        }

        setBusy(true, "Registering account...");
        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    ensureConnected(host, port);
                    Map<String, Object> data = new LinkedHashMap<>();
                    data.put("username", username);
                    data.put("password", password);
                    data.put("name", name);
                    data.put("role", role);
                    return client.sendRequest("REGISTER", data);
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                setBusy(false, "Ready.");
                if (error != null) {
                    connStatusLabel.setText("Disconnected: " + error.getMessage());
                    connStatusLabel.setForeground(UiStyle.DANGER);
                    UiStyle.showError(LoginFrame.this, "Connection error:\n" + error.getMessage());
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(LoginFrame.this, "Registration failed: " + resp.getErrorMessage());
                        return;
                    }
                    long userId = JsonUtil.getLong(resp.data, "user_id", 0);
                    connStatusLabel.setText("Connected to " + host + ":" + port);
                    connStatusLabel.setForeground(UiStyle.SUCCESS);
                    UiStyle.showInfo(LoginFrame.this,
                        "Registration successful! (User ID: " + userId + ")\nYou can now log in.");

                    loginUserField.setText(username);
                    loginPassField.setText("");
                    regPassField.setText("");
                    tabs.setSelectedIndex(0);
                    loginPassField.requestFocusInWindow();
                } catch (Exception ex) {
                    UiStyle.showError(LoginFrame.this, "Unexpected error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private static boolean isValidUsername(String username) {
        if (username == null || username.length() < Protocol.USERNAME_MIN || username.length() > Protocol.USERNAME_MAX) {
            return false;
        }
        for (int i = 0; i < username.length(); i++) {
            char c = username.charAt(i);
            boolean ok = (c >= 'a' && c <= 'z')
                || (c >= 'A' && c <= 'Z')
                || (c >= '0' && c <= '9')
                || c == '_' || c == '.';
            if (!ok) return false;
        }
        return true;
    }
}
