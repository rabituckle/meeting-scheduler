import javax.swing.SwingUtilities;

/**
 * Entry point for the Meeting Scheduler Java Swing GUI Client.
 * Usage:
 *   java -cp gui/build Main [host] [port]
 */
public class Main {

    public static void main(String[] args) {
        String host = Protocol.DEFAULT_HOST;
        int port = Protocol.DEFAULT_PORT;

        if (args.length >= 1 && !args[0].trim().isEmpty()) {
            host = args[0].trim();
        }
        if (args.length >= 2) {
            try {
                port = Integer.parseInt(args[1].trim());
            } catch (NumberFormatException ignored) {
            }
        }

        final String initialHost = host;
        final int initialPort = port;

        SwingUtilities.invokeLater(() -> {
            UiStyle.installLookAndFeel();
            LoginFrame frame = new LoginFrame(initialHost, initialPort);
            frame.setVisible(true);
        });
    }
}
