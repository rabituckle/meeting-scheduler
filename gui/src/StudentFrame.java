import java.awt.BorderLayout;
import java.awt.Color;
import java.awt.Dimension;
import java.awt.FlowLayout;
import java.awt.event.WindowAdapter;
import java.awt.event.WindowEvent;
import java.time.LocalDate;
import java.time.format.DateTimeParseException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import javax.swing.BorderFactory;
import javax.swing.JButton;
import javax.swing.JComboBox;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JOptionPane;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JTabbedPane;
import javax.swing.JTable;
import javax.swing.JTextField;
import javax.swing.SwingWorker;
import javax.swing.event.DocumentEvent;
import javax.swing.event.DocumentListener;
import javax.swing.table.DefaultTableModel;

/**
 * Student Dashboard covering:
 * - View teachers' available time slots (LIST_SLOTS) with teacher/type filtering
 * - Schedule individual meetings (BOOK mode=individual)
 * - Schedule group meetings (BOOK mode=group)
 * - View scheduled meetings for a specific week (VIEW_WEEK)
 * - Cancel scheduled meetings (CANCEL)
 */
public class StudentFrame extends JFrame {

    private final NetworkClient client;
    private final String host;
    private final int port;

    private final JLabel statusLabel;

    // Tab 1: Available Slots
    private final JTextField teacherFilterField;
    private final JComboBox<String> typeFilterBox;
    private final DefaultTableModel slotsTableModel;
    private final JTable slotsTable;
    private final JButton refreshSlotsBtn;
    private final JButton bookIndividualBtn;
    private final JButton bookGroupBtn;
    private List<Map<String, Object>> allSlots = new ArrayList<>();
    private List<Map<String, Object>> visibleSlots = new ArrayList<>();

    // Tab 2: Weekly Schedule
    private LocalDate currentWeekMonday;
    private final JTextField weekDateField;
    private final JLabel weekRangeLabel;
    private final DefaultTableModel weekTableModel;
    private final JTable weekTable;
    private final JButton loadWeekBtn;
    private final JButton cancelBookingBtn;
    private List<Map<String, Object>> weekBookings = new ArrayList<>();

    public StudentFrame(
        NetworkClient client,
        String host,
        int port,
        long userId,
        String username,
        String displayName
    ) {
        super("Meeting Scheduler — Student (" + displayName + ")");
        this.client = client;
        this.host = host;
        this.port = port;
        this.currentWeekMonday = Protocol.mondayOf(LocalDate.now());

        setDefaultCloseOperation(JFrame.DISPOSE_ON_CLOSE);
        setSize(940, 620);
        setMinimumSize(new Dimension(820, 520));
        setLocationRelativeTo(null);
        getContentPane().setBackground(UiStyle.BG_LIGHT);
        setLayout(new BorderLayout());

        // Top Header Bar
        JPanel header = new JPanel(new BorderLayout());
        header.setBackground(UiStyle.PRIMARY);
        header.setBorder(BorderFactory.createEmptyBorder(12, 18, 12, 18));

        JPanel titleBox = new JPanel(new BorderLayout());
        titleBox.setOpaque(false);
        JLabel title = new JLabel("Student Dashboard");
        title.setFont(UiStyle.FONT_TITLE);
        title.setForeground(Color.WHITE);
        JLabel userInfo = new JLabel("Signed in as: " + displayName + " (@" + username + ", ID #" + userId + ")");
        userInfo.setFont(UiStyle.FONT_SMALL);
        userInfo.setForeground(new Color(255, 225, 225));
        titleBox.add(title, BorderLayout.NORTH);
        titleBox.add(userInfo, BorderLayout.SOUTH);

        JButton logoutBtn = UiStyle.secondaryButton("Logout");
        logoutBtn.addActionListener(e -> performLogout());

        header.add(titleBox, BorderLayout.WEST);
        header.add(logoutBtn, BorderLayout.EAST);
        add(header, BorderLayout.NORTH);

        // Tabbed Workspace
        JTabbedPane tabs = new JTabbedPane();
        tabs.setFont(UiStyle.FONT_BOLD);
        tabs.setBorder(BorderFactory.createEmptyBorder(10, 12, 6, 12));

        // ============================================================
        // TAB 1: AVAILABLE TIME SLOTS
        // ============================================================
        JPanel slotsTab = new JPanel(new BorderLayout(0, 10));
        slotsTab.setBackground(UiStyle.BG_LIGHT);
        slotsTab.setBorder(BorderFactory.createEmptyBorder(8, 6, 6, 6));

        JPanel slotsToolbar = new JPanel(new FlowLayout(FlowLayout.LEFT, 8, 4));
        slotsToolbar.setBackground(UiStyle.CARD_BG);
        slotsToolbar.setBorder(BorderFactory.createLineBorder(UiStyle.BORDER_COLOR, 1, true));

        teacherFilterField = UiStyle.textField(16);
        typeFilterBox = new JComboBox<>(new String[]{"All Types", "individual", "group", "both"});
        typeFilterBox.setFont(UiStyle.FONT_BODY);
        refreshSlotsBtn = UiStyle.secondaryButton("Refresh Slots");

        slotsToolbar.add(new JLabel("Search Teacher:"));
        slotsToolbar.add(teacherFilterField);
        slotsToolbar.add(new JLabel("Slot Type:"));
        slotsToolbar.add(typeFilterBox);
        slotsToolbar.add(refreshSlotsBtn);

        slotsTableModel = new DefaultTableModel(
            new String[]{"Slot ID", "Teacher", "Date & Time", "Type", "Seats", "Mode Status"}, 0
        ) {
            @Override
            public boolean isCellEditable(int row, int col) {
                return false;
            }
        };
        slotsTable = new JTable(slotsTableModel);
        UiStyle.styleTable(slotsTable);
        slotsTable.getColumnModel().getColumn(0).setPreferredWidth(65);
        slotsTable.getColumnModel().getColumn(1).setPreferredWidth(170);
        slotsTable.getColumnModel().getColumn(2).setPreferredWidth(230);
        slotsTable.getColumnModel().getColumn(3).setPreferredWidth(90);
        slotsTable.getColumnModel().getColumn(4).setPreferredWidth(75);
        slotsTable.getColumnModel().getColumn(5).setPreferredWidth(170);

        JPanel slotsActionPanel = new JPanel(new BorderLayout());
        slotsActionPanel.setBackground(UiStyle.BG_LIGHT);
        JLabel bookHint = new JLabel("Select a slot above, then choose Individual or Group booking:");
        bookHint.setFont(UiStyle.FONT_SMALL);
        bookHint.setForeground(UiStyle.TEXT_MUTED);

        JPanel bookButtons = new JPanel(new FlowLayout(FlowLayout.RIGHT, 8, 0));
        bookButtons.setBackground(UiStyle.BG_LIGHT);
        bookIndividualBtn = UiStyle.primaryButton("Book Individual Meeting");
        bookGroupBtn = UiStyle.accentButton("Book Group Meeting");
        bookButtons.add(bookIndividualBtn);
        bookButtons.add(bookGroupBtn);

        slotsActionPanel.add(bookHint, BorderLayout.WEST);
        slotsActionPanel.add(bookButtons, BorderLayout.EAST);

        slotsTab.add(slotsToolbar, BorderLayout.NORTH);
        slotsTab.add(new JScrollPane(slotsTable), BorderLayout.CENTER);
        slotsTab.add(slotsActionPanel, BorderLayout.SOUTH);

        tabs.addTab("Available Time Slots", slotsTab);

        // ============================================================
        // TAB 2: MY WEEKLY SCHEDULE
        // ============================================================
        JPanel weekTab = new JPanel(new BorderLayout(0, 10));
        weekTab.setBackground(UiStyle.BG_LIGHT);
        weekTab.setBorder(BorderFactory.createEmptyBorder(8, 6, 6, 6));

        JPanel weekToolbar = new JPanel(new FlowLayout(FlowLayout.LEFT, 8, 4));
        weekToolbar.setBackground(UiStyle.CARD_BG);
        weekToolbar.setBorder(BorderFactory.createLineBorder(UiStyle.BORDER_COLOR, 1, true));

        JButton prevWeekBtn = UiStyle.secondaryButton("< Prev Week");
        JButton thisWeekBtn = UiStyle.secondaryButton("This Week");
        JButton nextWeekBtn = UiStyle.secondaryButton("Next Week >");
        weekDateField = UiStyle.textField(10);
        weekDateField.setText(Protocol.DATE_FMT.format(currentWeekMonday));
        loadWeekBtn = UiStyle.accentButton("Load Week");
        weekRangeLabel = new JLabel();
        weekRangeLabel.setFont(UiStyle.FONT_BOLD);
        weekRangeLabel.setForeground(UiStyle.PRIMARY);
        updateWeekRangeLabel();

        weekToolbar.add(prevWeekBtn);
        weekToolbar.add(thisWeekBtn);
        weekToolbar.add(nextWeekBtn);
        weekToolbar.add(new JLabel("Date (YYYY-MM-DD):"));
        weekToolbar.add(weekDateField);
        weekToolbar.add(loadWeekBtn);
        weekToolbar.add(weekRangeLabel);

        weekTableModel = new DefaultTableModel(
            new String[]{"Booking ID", "Slot ID", "Teacher", "Date & Time", "Mode", "Slot Type", "Status"}, 0
        ) {
            @Override
            public boolean isCellEditable(int row, int col) {
                return false;
            }
        };
        weekTable = new JTable(weekTableModel);
        UiStyle.styleTable(weekTable);
        weekTable.getColumnModel().getColumn(0).setPreferredWidth(80);
        weekTable.getColumnModel().getColumn(1).setPreferredWidth(65);
        weekTable.getColumnModel().getColumn(2).setPreferredWidth(170);
        weekTable.getColumnModel().getColumn(3).setPreferredWidth(230);
        weekTable.getColumnModel().getColumn(4).setPreferredWidth(90);
        weekTable.getColumnModel().getColumn(5).setPreferredWidth(85);
        weekTable.getColumnModel().getColumn(6).setPreferredWidth(90);

        JPanel weekActionPanel = new JPanel(new BorderLayout());
        weekActionPanel.setBackground(UiStyle.BG_LIGHT);
        JLabel cancelHint = new JLabel("Select an upcoming meeting to cancel (cancellations allowed before start time).");
        cancelHint.setFont(UiStyle.FONT_SMALL);
        cancelHint.setForeground(UiStyle.TEXT_MUTED);
        cancelBookingBtn = UiStyle.dangerButton("Cancel Selected Booking");

        weekActionPanel.add(cancelHint, BorderLayout.WEST);
        weekActionPanel.add(cancelBookingBtn, BorderLayout.EAST);

        weekTab.add(weekToolbar, BorderLayout.NORTH);
        weekTab.add(new JScrollPane(weekTable), BorderLayout.CENTER);
        weekTab.add(weekActionPanel, BorderLayout.SOUTH);

        tabs.addTab("My Weekly Schedule", weekTab);

        add(tabs, BorderLayout.CENTER);

        // Bottom Status Bar
        statusLabel = new JLabel("Loading slots and weekly schedule...");
        add(UiStyle.createStatusBar(statusLabel, client.getEndpoint()), BorderLayout.SOUTH);

        // Listeners
        refreshSlotsBtn.addActionListener(e -> loadAvailableSlots());
        bookIndividualBtn.addActionListener(e -> bookSelectedSlot("individual"));
        bookGroupBtn.addActionListener(e -> bookSelectedSlot("group"));

        typeFilterBox.addActionListener(e -> applySlotFilters());
        teacherFilterField.getDocument().addDocumentListener(new DocumentListener() {
            @Override public void insertUpdate(DocumentEvent e) { applySlotFilters(); }
            @Override public void removeUpdate(DocumentEvent e) { applySlotFilters(); }
            @Override public void changedUpdate(DocumentEvent e) { applySlotFilters(); }
        });

        prevWeekBtn.addActionListener(e -> {
            currentWeekMonday = currentWeekMonday.minusWeeks(1);
            weekDateField.setText(Protocol.DATE_FMT.format(currentWeekMonday));
            updateWeekRangeLabel();
            loadWeeklySchedule();
        });
        thisWeekBtn.addActionListener(e -> {
            currentWeekMonday = Protocol.mondayOf(LocalDate.now());
            weekDateField.setText(Protocol.DATE_FMT.format(currentWeekMonday));
            updateWeekRangeLabel();
            loadWeeklySchedule();
        });
        nextWeekBtn.addActionListener(e -> {
            currentWeekMonday = currentWeekMonday.plusWeeks(1);
            weekDateField.setText(Protocol.DATE_FMT.format(currentWeekMonday));
            updateWeekRangeLabel();
            loadWeeklySchedule();
        });
        loadWeekBtn.addActionListener(e -> loadWeekFromField());
        weekDateField.addActionListener(e -> loadWeekFromField());
        cancelBookingBtn.addActionListener(e -> cancelSelectedBooking());

        tabs.addChangeListener(e -> {
            if (tabs.getSelectedIndex() == 0) {
                loadAvailableSlots();
            } else {
                loadWeeklySchedule();
            }
        });

        addWindowListener(new WindowAdapter() {
            @Override
            public void windowClosing(WindowEvent e) {
                client.disconnect();
            }
        });

        // Initial load
        loadAvailableSlots();
        loadWeeklySchedule();
    }

    private void updateWeekRangeLabel() {
        LocalDate sunday = currentWeekMonday.plusDays(6);
        weekRangeLabel.setText("  " + Protocol.DATE_FMT.format(currentWeekMonday)
            + " to " + Protocol.DATE_FMT.format(sunday));
    }

    private void loadWeekFromField() {
        try {
            LocalDate picked = Protocol.parseDate(weekDateField.getText());
            currentWeekMonday = Protocol.mondayOf(picked);
            weekDateField.setText(Protocol.DATE_FMT.format(currentWeekMonday));
            updateWeekRangeLabel();
            loadWeeklySchedule();
        } catch (DateTimeParseException ex) {
            UiStyle.showError(this, "Invalid date format. Please use YYYY-MM-DD.");
        }
    }

    private void handleNetworkFailure(Exception ex) {
        UiStyle.showError(this, "Lost connection to server:\n" + ex.getMessage() + "\nReturning to login screen.");
        client.disconnect();
        dispose();
        new LoginFrame(host, port).setVisible(true);
    }

    private void loadAvailableSlots() {
        refreshSlotsBtn.setEnabled(false);
        statusLabel.setText("Fetching available slots...");
        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    return client.sendRequest("LIST_SLOTS", new LinkedHashMap<>());
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                refreshSlotsBtn.setEnabled(true);
                if (error != null) {
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(StudentFrame.this, "Failed to load slots: " + resp.getErrorMessage());
                        statusLabel.setText("Failed to load slots.");
                        return;
                    }
                    allSlots = JsonUtil.getObjectList(resp.data, "slots");
                    applySlotFilters();
                    statusLabel.setText("Loaded " + allSlots.size() + " available slot(s).");
                } catch (Exception ex) {
                    UiStyle.showError(StudentFrame.this, "Error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void applySlotFilters() {
        String teacherQuery = teacherFilterField.getText().trim().toLowerCase();
        String typeFilter = (String) typeFilterBox.getSelectedItem();

        visibleSlots = new ArrayList<>();
        slotsTableModel.setRowCount(0);

        for (Map<String, Object> slot : allSlots) {
            String teacherName = JsonUtil.getString(slot, "teacher_name", "Unknown");
            String type = JsonUtil.getString(slot, "type", "unknown");

            if (!teacherQuery.isEmpty() && !teacherName.toLowerCase().contains(teacherQuery)) {
                continue;
            }
            if (typeFilter != null && !"All Types".equals(typeFilter) && !typeFilter.equals(type)) {
                continue;
            }

            long slotId = JsonUtil.getLong(slot, "slot_id", 0);
            long start = JsonUtil.getLong(slot, "start_time", 0);
            long end = JsonUtil.getLong(slot, "end_time", 0);
            int active = JsonUtil.getInt(slot, "active_count", 0);
            int maxSize = JsonUtil.getInt(slot, "max_size", 0);
            boolean modeLocked = JsonUtil.getBoolean(slot, "mode_locked", false);
            String lockedMode = JsonUtil.getString(slot, "locked_mode", null);

            String modeStatus;
            if ("individual".equals(type)) {
                modeStatus = "Individual only";
            } else if ("group".equals(type)) {
                modeStatus = "Group only";
            } else if (modeLocked && lockedMode != null) {
                if ("individual".equals(lockedMode) && active >= 1) {
                    modeStatus = "Locked: individual (Full)";
                } else {
                    modeStatus = "Locked: " + lockedMode;
                }
            } else {
                modeStatus = "Open (individual / group)";
            }

            visibleSlots.add(slot);
            slotsTableModel.addRow(new Object[]{
                slotId,
                teacherName,
                Protocol.formatRange(start, end),
                type,
                active + " / " + maxSize,
                modeStatus
            });
        }
    }

    private void bookSelectedSlot(String mode) {
        int row = slotsTable.getSelectedRow();
        if (row < 0 || row >= visibleSlots.size()) {
            UiStyle.showError(this, "Please select a time slot from the table first.");
            return;
        }

        Map<String, Object> slot = visibleSlots.get(row);
        long slotId = JsonUtil.getLong(slot, "slot_id", 0);
        String teacherName = JsonUtil.getString(slot, "teacher_name", "Unknown");
        String timeStr = Protocol.formatRange(
            JsonUtil.getLong(slot, "start_time", 0),
            JsonUtil.getLong(slot, "end_time", 0)
        );

        int confirm = JOptionPane.showConfirmDialog(
            this,
            "Confirm " + mode.toUpperCase() + " booking?\n\n"
                + "Slot ID: " + slotId + "\n"
                + "Teacher: " + teacherName + "\n"
                + "Time: " + timeStr + "\n"
                + "Mode: " + mode,
            "Confirm Booking",
            JOptionPane.YES_NO_OPTION
        );
        if (confirm != JOptionPane.YES_OPTION) return;

        bookIndividualBtn.setEnabled(false);
        bookGroupBtn.setEnabled(false);
        statusLabel.setText("Booking slot #" + slotId + " (" + mode + ")...");

        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    Map<String, Object> data = new LinkedHashMap<>();
                    data.put("slot_id", slotId);
                    data.put("mode", mode);
                    return client.sendRequest("BOOK", data);
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                bookIndividualBtn.setEnabled(true);
                bookGroupBtn.setEnabled(true);
                if (error != null) {
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(StudentFrame.this, "Booking failed: " + resp.getErrorMessage());
                        statusLabel.setText("Booking failed.");
                        return;
                    }
                    long bookingId = JsonUtil.getLong(resp.data, "booking_id", 0);
                    UiStyle.showInfo(StudentFrame.this,
                        "Meeting booked successfully!\nBooking ID: " + bookingId + "\nMode: " + mode);
                    loadAvailableSlots();
                    loadWeeklySchedule();
                } catch (Exception ex) {
                    UiStyle.showError(StudentFrame.this, "Error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void loadWeeklySchedule() {
        long startEpoch = Protocol.startOfDayEpoch(currentWeekMonday);
        long endEpoch = Protocol.startOfDayEpoch(currentWeekMonday.plusDays(7));

        loadWeekBtn.setEnabled(false);
        statusLabel.setText("Loading weekly schedule...");

        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    Map<String, Object> data = new LinkedHashMap<>();
                    data.put("start_time", startEpoch);
                    data.put("end_time", endEpoch);
                    return client.sendRequest("VIEW_WEEK", data);
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                loadWeekBtn.setEnabled(true);
                if (error != null) {
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(StudentFrame.this, "Failed to load weekly schedule: " + resp.getErrorMessage());
                        statusLabel.setText("Failed to load weekly schedule.");
                        return;
                    }
                    weekBookings = JsonUtil.getObjectList(resp.data, "bookings");
                    weekTableModel.setRowCount(0);

                    for (Map<String, Object> b : weekBookings) {
                        long bookingId = JsonUtil.getLong(b, "booking_id", 0);
                        long slotId = JsonUtil.getLong(b, "slot_id", 0);
                        String teacher = JsonUtil.getString(b, "teacher_name", "Unknown");
                        long start = JsonUtil.getLong(b, "start_time", 0);
                        long end = JsonUtil.getLong(b, "end_time", 0);
                        String mode = JsonUtil.getString(b, "mode", "");
                        String slotType = JsonUtil.getString(b, "slot_type", "");
                        String phase = Protocol.meetingPhase(start, end);

                        weekTableModel.addRow(new Object[]{
                            bookingId,
                            slotId,
                            teacher,
                            Protocol.formatRange(start, end),
                            mode,
                            slotType,
                            phase
                        });
                    }
                    statusLabel.setText("Found " + weekBookings.size() + " meeting(s) for week of "
                        + Protocol.DATE_FMT.format(currentWeekMonday) + ".");
                } catch (Exception ex) {
                    UiStyle.showError(StudentFrame.this, "Error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void cancelSelectedBooking() {
        int row = weekTable.getSelectedRow();
        if (row < 0 || row >= weekBookings.size()) {
            UiStyle.showError(this, "Please select a booking from your weekly schedule first.");
            return;
        }

        Map<String, Object> b = weekBookings.get(row);
        long bookingId = JsonUtil.getLong(b, "booking_id", 0);
        String teacher = JsonUtil.getString(b, "teacher_name", "Unknown");
        String timeStr = Protocol.formatRange(
            JsonUtil.getLong(b, "start_time", 0),
            JsonUtil.getLong(b, "end_time", 0)
        );

        int confirm = JOptionPane.showConfirmDialog(
            this,
            "Cancel this scheduled meeting?\n\n"
                + "Booking ID: " + bookingId + "\n"
                + "Teacher: " + teacher + "\n"
                + "Time: " + timeStr,
            "Confirm Cancellation",
            JOptionPane.YES_NO_OPTION,
            JOptionPane.WARNING_MESSAGE
        );
        if (confirm != JOptionPane.YES_OPTION) return;

        cancelBookingBtn.setEnabled(false);
        statusLabel.setText("Cancelling booking #" + bookingId + "...");

        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    Map<String, Object> data = new LinkedHashMap<>();
                    data.put("booking_id", bookingId);
                    return client.sendRequest("CANCEL", data);
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                cancelBookingBtn.setEnabled(true);
                if (error != null) {
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(StudentFrame.this, "Cancellation failed: " + resp.getErrorMessage());
                        statusLabel.setText("Cancellation failed.");
                        return;
                    }
                    UiStyle.showInfo(StudentFrame.this, "Booking #" + bookingId + " cancelled successfully.");
                    loadWeeklySchedule();
                    loadAvailableSlots();
                } catch (Exception ex) {
                    UiStyle.showError(StudentFrame.this, "Error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void performLogout() {
        statusLabel.setText("Logging out...");
        new SwingWorker<Void, Void>() {
            @Override
            protected Void doInBackground() {
                try {
                    client.sendRequest("LOGOUT", new LinkedHashMap<>());
                } catch (Exception ignored) {
                } finally {
                    client.disconnect();
                }
                return null;
            }

            @Override
            protected void done() {
                dispose();
                new LoginFrame(host, port).setVisible(true);
            }
        }.execute();
    }
}
