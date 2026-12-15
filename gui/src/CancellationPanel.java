import java.awt.BorderLayout;
import java.time.LocalTime;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ExecutionException;
import javax.swing.BorderFactory;
import javax.swing.JButton;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JTable;
import javax.swing.SwingWorker;
import javax.swing.Timer;
import javax.swing.table.DefaultTableModel;

final class CancellationPanel extends JPanel {
    private record Cancellation(long bookingId, String student, String appointment, long cancelledAt) {
        static Cancellation from(Map<String, Object> item) {
            String appointment = "Original time unavailable";
            if (item.get("start_time") instanceof Number start &&
                item.get("end_time") instanceof Number end) {
                appointment = Protocol.formatRange(start.longValue(), end.longValue());
            }

            return new Cancellation(
                JsonUtil.getLong(item, "booking_id", 0),
                JsonUtil.getString(item, "student_name", ""),
                appointment,
                JsonUtil.getLong(item, "cancelled_at", 0)
            );
        }
    }

    private final NetworkClient client;
    private final Set<Long> seen = new HashSet<>();
    private final JLabel status = new JLabel("Loading cancellations...");
    private final JButton refresh = UiStyle.secondaryButton("Refresh");
    private final JPanel banner = new JPanel(new BorderLayout(12, 0));
    private final JLabel bannerMessage = new JLabel();
    private final DefaultTableModel model = new DefaultTableModel(
        new String[]{"Booking ID", "Student", "Appointment at cancellation", "Cancelled at"}, 0
    ) {
        @Override
        public boolean isCellEditable(int row, int column) {
            return false;
        }
    };
    private final JTable table = new JTable(model);
    private final Timer pollTimer = new Timer(5000, event -> load());
    private final Timer bannerTimer = new Timer(6000, event -> hideBanner());
    private List<Cancellation> displayed = List.of();
    private boolean loaded;
    private boolean loading;
    private boolean stopped;
    private int bannerCount;

    CancellationPanel(NetworkClient client, Runnable openTab) {
        super(new BorderLayout(0, 8));
        this.client = client;
        setBorder(BorderFactory.createEmptyBorder(8, 4, 8, 4));

        JPanel toolbar = new JPanel(new BorderLayout(10, 0));
        toolbar.add(status, BorderLayout.CENTER);
        toolbar.add(refresh, BorderLayout.EAST);
        refresh.addActionListener(event -> load());
        UiStyle.styleTable(table);
        table.getColumnModel().getColumn(0).setPreferredWidth(85);
        table.getColumnModel().getColumn(1).setPreferredWidth(170);
        table.getColumnModel().getColumn(2).setPreferredWidth(260);
        table.getColumnModel().getColumn(3).setPreferredWidth(170);
        add(toolbar, BorderLayout.NORTH);
        add(new JScrollPane(table), BorderLayout.CENTER);

        banner.setBackground(UiStyle.BG_LIGHT);
        banner.setBorder(BorderFactory.createEmptyBorder(6, 16, 6, 16));
        bannerMessage.setFont(UiStyle.FONT_BOLD);
        banner.add(bannerMessage, BorderLayout.CENTER);
        JButton view = UiStyle.accentButton("View");
        JButton dismiss = UiStyle.secondaryButton("×");
        dismiss.getAccessibleContext().setAccessibleName("Dismiss cancellation notification");
        view.addActionListener(event -> {
            hideBanner();
            openTab.run();
        });
        dismiss.addActionListener(event -> hideBanner());
        JPanel buttons = new JPanel(new BorderLayout(6, 0));
        buttons.setOpaque(false);
        buttons.add(view, BorderLayout.WEST);
        buttons.add(dismiss, BorderLayout.EAST);
        banner.add(buttons, BorderLayout.EAST);
        banner.setVisible(false);
        bannerTimer.setRepeats(false);
    }

    JPanel banner() {
        return banner;
    }

    void start() {
        load();
        pollTimer.start();
    }

    void stop() {
        stopped = true;
        pollTimer.stop();
        hideBanner();
        refresh.setEnabled(false);
    }

    private void load() {
        if (stopped || loading) {
            return;
        }

        loading = true;
        refresh.setEnabled(false);
        new SwingWorker<NetworkClient.Response, Void>() {
            private boolean disconnected;

            @Override
            protected NetworkClient.Response doInBackground() throws Exception {
                try {
                    return client.sendRequest("LIST_CANCELLATIONS", Map.of());
                } catch (Exception ex) {
                    disconnected = !client.isConnected();
                    throw ex;
                }
            }

            @Override
            protected void done() {
                loading = false;
                if (stopped) {
                    return;
                }

                refresh.setEnabled(true);
                try {
                    NetworkClient.Response response = get();
                    if (response.isOk()) {
                        updateList(response.data);
                    } else {
                        status.setText("Cancellations could not be refreshed: " + response.getErrorMessage());
                        if (response.code == Protocol.CODE_WRONG_STATE) {
                            stop();
                        }
                    }
                } catch (InterruptedException ex) {
                    Thread.currentThread().interrupt();
                    status.setText("Cancellations could not be refreshed.");
                } catch (ExecutionException ex) {
                    status.setText("Cancellations could not be refreshed.");
                    if (disconnected) {
                        stop();
                    }
                }
            }
        }.execute();
    }

    private void updateList(Map<String, Object> data) {
        List<Cancellation> entries = JsonUtil.getObjectList(data, "cancellations")
            .stream().map(Cancellation::from).toList();

        int newCount = 0;
        Cancellation newest = null;
        for (Cancellation entry : entries) {
            if (seen.add(entry.bookingId()) && loaded) {
                if (newest == null) {
                    newest = entry;
                }
                newCount++;
            }
        }
        loaded = true;

        if (!displayed.equals(entries)) {
            int selectedRow = table.getSelectedRow();
            long selectedId = selectedRow < 0 ? 0 : displayed.get(selectedRow).bookingId();

            model.setRowCount(0);
            for (Cancellation entry : entries) {
                model.addRow(new Object[]{
                    entry.bookingId(), entry.student(), entry.appointment(),
                    Protocol.formatTimestamp(entry.cancelledAt())
                });
                if (entry.bookingId() == selectedId) {
                    int row = model.getRowCount() - 1;
                    table.setRowSelectionInterval(row, row);
                }
            }
            displayed = entries;
        }

        String count = entries.isEmpty() ? "No cancellations yet" : entries.size() + " cancellation(s)";
        if (JsonUtil.getBoolean(data, "truncated", false)) {
            count = "Showing the " + entries.size() + " most recent cancellations";
        }
        status.setText(count + " · Updated " + LocalTime.now().format(Protocol.TIME_FMT));

        if (newest != null) {
            bannerCount += newCount;
            bannerMessage.setText(bannerCount == 1
                ? newest.student() + " cancelled booking #" + newest.bookingId()
                : bannerCount + " new cancellations");
            banner.setVisible(true);
            bannerTimer.restart();
        }
    }

    private void hideBanner() {
        bannerTimer.stop();
        banner.setVisible(false);
        bannerCount = 0;
    }
}
