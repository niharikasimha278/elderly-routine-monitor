

document.addEventListener("DOMContentLoaded", () => {
    const $ = (id) => document.getElementById(id);

    let activities = [];
    let familyMembers = [];
    let alertHistory = [];
    let weeklyChart = null;
    let editingActivityIndex = null;
    let editingFamilyIndex = null;

    // =====================================================
    // API HELPER
    // =====================================================

    async function apiRequest(url, options = {}) {
        const response = await fetch(url, {
            ...options,
            headers: {
                ...(options.headers || {})
            }
        });

        let data;

        try {
            data = await response.json();
        } catch {
            throw new Error("The server returned an invalid response.");
        }

        if (!response.ok) {
            throw new Error(
                data.message || data.error || "Something went wrong."
            );
        }

        return data;
    }

    function showMessage(message) {
        alert(message);
    }

    function setText(id, value) {
        const element = $(id);
        if (element) element.textContent = value ?? "";
    }

    function createElement(tag, className, text) {
        const element = document.createElement(tag);

        if (className) element.className = className;
        if (text !== undefined) element.textContent = text;

        return element;
    }

    // =====================================================
    // TIME AND DATE
    // =====================================================

    function formatTime(time) {
        if (!time) return "";

        const value = String(time).trim();

        const match = value.match(
            /^(\d{1,2}):(\d{2})(?::\d{2})?$/
        );

        if (match) {
            let hour = Number(match[1]);
            const minute = match[2];
            const period = hour >= 12 ? "PM" : "AM";

            hour = hour % 12 || 12;

            return `${String(hour).padStart(2, "0")}:${minute} ${period}`;
        }

        return value;
    }

    function getTodayDate() {
        return new Date().toLocaleDateString("en-IN", {
            weekday: "long",
            year: "numeric",
            month: "long",
            day: "numeric"
        });
    }

    // =====================================================
    // LOAD DASHBOARD
    // =====================================================

    async function loadDashboard() {
        try {
            const data = await apiRequest("/api/data");

            // IMPORTANT: Match the actual Flask response.
            const profile = data.profile || {};

            activities = (data.activities || []).map(activity => ({
                ...activity,
                status: String(activity.status || "Pending").toLowerCase()
            }));

            familyMembers = data.family || [];
            alertHistory = data.alerts || [];

            renderProfile(profile);
            renderStatistics();
            renderActivities();
            renderFamily();
            renderAlerts();

            await loadWeeklyReport();

        } catch (error) {
            console.error("Dashboard error:", error);
            showMessage("Unable to load dashboard: " + error.message);
        }
    }

    window.loadDashboard = loadDashboard;

    // =====================================================
    // PROFILE
    // =====================================================

    function renderProfile(profile) {
        setText("profileName", profile.name || "Elderly Person");
        setText("profileId", profile.id || "");
        setText("profileAge", profile.age || "");
        setText("todayDate", getTodayDate());
    }

    // =====================================================
    // STATISTICS
    // =====================================================

    function renderStatistics() {
        const totalActivities = activities.length;
        const totalFamily = familyMembers.length;
        const totalAlerts = alertHistory.length;

        const completed = activities.filter(
            activity => activity.status === "completed"
        ).length;

        const missed = activities.filter(
            activity => activity.status === "missed"
        ).length;

        const pending = activities.filter(
            activity => activity.status === "pending"
        ).length;

        setText("totalActivities", totalActivities);
        setText("totalFamily", totalFamily);
        setText("totalAlerts", totalAlerts);

        setText("scheduledCount", totalActivities);
        setText("completedCount", completed);
        setText("pendingCount", pending);
        setText("missedCount", missed);
    }

    // =====================================================
    // ACTIVITIES
    // =====================================================

    function renderActivities() {
        const table = $("activityTable");

        if (!table) return;

        table.replaceChildren();

        if (activities.length === 0) {
            const row = document.createElement("tr");
            const cell = createElement(
                "td",
                "empty-state",
                "No activities added yet. Add your first activity above."
            );

            cell.colSpan = 4;
            row.appendChild(cell);
            table.appendChild(row);
            return;
        }

        activities.forEach((activity, index) => {
            const row = document.createElement("tr");

            const nameCell = createElement(
                "td",
                "",
                activity.name || "Activity"
            );

            const timeCell = createElement(
                "td",
                "",
                formatTime(activity.time_display || activity.time)
            );

            const status = activity.status || "pending";

            const statusCell = document.createElement("td");

            const badge = createElement(
                "span",
                `status-badge ${status}`,
                status.charAt(0).toUpperCase() + status.slice(1)
            );

            statusCell.appendChild(badge);

            const actionCell = createElement("td", "action-buttons");

            const completeButton = createElement(
                "button",
                "complete-button",
                "Complete"
            );

            completeButton.type = "button";
            completeButton.addEventListener("click", () => {
                updateActivityStatus(index, "completed");
            });

            const missedButton = createElement(
                "button",
                "missed-button",
                "Missed"
            );

            missedButton.type = "button";
            missedButton.addEventListener("click", () => {
                updateActivityStatus(index, "missed");
            });

            const editButton = createElement(
                "button",
                "edit-button",
                "Edit"
            );

            editButton.type = "button";
            editButton.addEventListener("click", () => {
                editActivity(index);
            });

            const deleteButton = createElement(
                "button",
                "delete-button",
                "Delete"
            );

            deleteButton.type = "button";
            deleteButton.addEventListener("click", () => {
                deleteActivity(index);
            });

            actionCell.append(
                completeButton,
                missedButton,
                editButton,
                deleteButton
            );

            row.append(
                nameCell,
                timeCell,
                statusCell,
                actionCell
            );

            table.appendChild(row);
        });
    }

    async function updateActivityStatus(index, status) {
        try {
            await apiRequest(`/api/activities/${index}/status`, {
                method: "POST",
                headers: {
                    "Content-Type": "application/json"
                },
                body: JSON.stringify({ status })
            });

            showMessage("Activity status updated successfully.");
            await loadDashboard();

        } catch (error) {
            showMessage(error.message);
        }
    }

    function editActivity(index) {
        const activity = activities[index];

        if (!activity) return;

        editingActivityIndex = index;

        $("activityName").value = activity.name || "";
        $("activityTime").value = formatTime(activity.time);

        const button = $("activityForm")
            ?.querySelector('button[type="submit"]');

        if (button) button.textContent = "Update Activity";

        const cancelButton = $("cancelActivityEdit");

        if (cancelButton) cancelButton.style.display = "inline-block";

        $("activityName")?.focus();
    }

    function resetActivityForm() {
        editingActivityIndex = null;
        $("activityForm")?.reset();

        const button = $("activityForm")
            ?.querySelector('button[type="submit"]');

        if (button) button.textContent = "Add Activity";

        const cancelButton = $("cancelActivityEdit");

        if (cancelButton) cancelButton.style.display = "none";
    }

    async function saveActivity(event) {
        event.preventDefault();

        const name = $("activityName").value.trim();
        const time = $("activityTime").value.trim().toUpperCase();

        const timePattern =
            /^(0[1-9]|1[0-2]):[0-5][0-9] (AM|PM)$/;

        if (!name) {
            showMessage("Please enter an activity name.");
            return;
        }

        if (!timePattern.test(time)) {
            showMessage("Enter time like 08:30 AM or 07:45 PM.");
            return;
        }

        const activityData = { name, time };

        try {
            if (editingActivityIndex !== null) {
                await apiRequest(
                    `/api/activities/${editingActivityIndex}`,
                    {
                        method: "PUT",
                        headers: {
                            "Content-Type": "application/json"
                        },
                        body: JSON.stringify(activityData)
                    }
                );

                showMessage("Activity updated successfully.");

            } else {
                await apiRequest("/api/activities", {
                    method: "POST",
                    headers: {
                        "Content-Type": "application/json"
                    },
                    body: JSON.stringify(activityData)
                });

                showMessage("Activity added successfully.");
            }

            resetActivityForm();
            await loadDashboard();

        } catch (error) {
            showMessage(error.message);
        }
    }

    async function deleteActivity(index) {
        if (!confirm("Are you sure you want to delete this activity?")) {
            return;
        }

        try {
            await apiRequest(`/api/activities/${index}`, {
                method: "DELETE"
            });

            showMessage("Activity deleted successfully.");
            await loadDashboard();

        } catch (error) {
            showMessage(error.message);
        }
    }

    // =====================================================
    // FAMILY MEMBERS
    // =====================================================

    function renderFamily() {
        const list = $("familyList");

        if (!list) return;

        list.replaceChildren();

        if (familyMembers.length === 0) {
            list.appendChild(
                createElement(
                    "p",
                    "empty-state",
                    "No family members added yet."
                )
            );
            return;
        }

        familyMembers.forEach((member, index) => {
            const item = createElement("div", "family-member");

            const details = createElement("div", "family-details");

            details.append(
                createElement("h4", "", member.name || "Family Member"),
                createElement("p", "", member.phone || "")
            );

            const actions = createElement("div", "family-actions");

            const editButton = createElement(
                "button",
                "edit-button",
                "Edit"
            );

            editButton.type = "button";
            editButton.addEventListener("click", () => {
                editFamilyMember(index);
            });

            const deleteButton = createElement(
                "button",
                "delete-button",
                "Delete"
            );

            deleteButton.type = "button";
            deleteButton.addEventListener("click", () => {
                deleteFamilyMember(index);
            });

            actions.append(editButton, deleteButton);
            item.append(details, actions);

            list.appendChild(item);
        });
    }

    function editFamilyMember(index) {
        const member = familyMembers[index];

        if (!member) return;

        editingFamilyIndex = index;

        $("familyName").value = member.name || "";
        $("familyPhone").value = member.phone || "";

        const button = $("familyForm")
            ?.querySelector('button[type="submit"]');

        if (button) button.textContent = "Update Family Member";

        const cancelButton = $("cancelFamilyEdit");

        if (cancelButton) cancelButton.style.display = "inline-block";

        $("familyName")?.focus();
    }

    function resetFamilyForm() {
        editingFamilyIndex = null;
        $("familyForm")?.reset();

        const button = $("familyForm")
            ?.querySelector('button[type="submit"]');

        if (button) button.textContent = "Add Family Member";

        const cancelButton = $("cancelFamilyEdit");

        if (cancelButton) cancelButton.style.display = "none";
    }

    async function saveFamilyMember(event) {
        event.preventDefault();

        const name = $("familyName").value.trim();
        const phone = $("familyPhone").value.trim();

        if (!name || !phone) {
            showMessage("Enter the family member's name and phone number.");
            return;
        }

        const phonePattern = /^\+?[0-9\s-]{10,16}$/;

        if (!phonePattern.test(phone)) {
            showMessage("Please enter a valid phone number.");
            return;
        }

        const memberData = { name, phone };

        try {
            if (editingFamilyIndex !== null) {
                await apiRequest(
                    `/api/family/${editingFamilyIndex}`,
                    {
                        method: "PUT",
                        headers: {
                            "Content-Type": "application/json"
                        },
                        body: JSON.stringify(memberData)
                    }
                );

                showMessage("Family member updated successfully.");

            } else {
                await apiRequest("/api/family", {
                    method: "POST",
                    headers: {
                        "Content-Type": "application/json"
                    },
                    body: JSON.stringify(memberData)
                });

                showMessage("Family member added successfully.");
            }

            resetFamilyForm();
            await loadDashboard();

        } catch (error) {
            showMessage(error.message);
        }
    }

    async function deleteFamilyMember(index) {
        if (!confirm("Are you sure you want to delete this family member?")) {
            return;
        }

        try {
            await apiRequest(`/api/family/${index}`, {
                method: "DELETE"
            });

            showMessage("Family member deleted successfully.");
            await loadDashboard();

        } catch (error) {
            showMessage(error.message);
        }
    }

    // =====================================================
    // ALERT HISTORY
    // =====================================================

    function renderAlerts() {
        const list = $("alertList");

        if (!list) return;

        list.replaceChildren();

        if (alertHistory.length === 0) {
            list.appendChild(
                createElement(
                    "p",
                    "empty-state",
                    "No alerts recorded yet."
                )
            );
            return;
        }

        alertHistory.forEach(alert => {
            const item = createElement("div", "alert-item");

            item.textContent = String(alert);

            list.appendChild(item);
        });
    }

    // =====================================================
    // WEEKLY REPORT AND GRAPH
    // =====================================================

    async function loadWeeklyReport() {
        try {
            const data = await apiRequest("/api/weekly");

            // IMPORTANT: Match Flask's nested weekly response.
            const weekly = data.weekly || {};
            const days = weekly.days || [];
            const totals = weekly.totals || {};

            setText("weeklyScheduled", totals.scheduled || 0);
            setText("weeklyCompleted", totals.completed || 0);
            setText("weeklyMissed", totals.missed || 0);

            const canvas = $("weeklyChart");

            if (!canvas) return;

            if (typeof Chart === "undefined") {
                console.error("Chart.js has not loaded.");
                return;
            }

            const labels = days.map(day => day.day || day.date || "");

            const completed = days.map(day =>
                Number(day.completed || 0)
            );

            const missed = days.map(day =>
                Number(day.missed || 0)
            );

            const scheduled = days.map(day =>
                Number(day.scheduled || 0)
            );

            if (weeklyChart) {
                weeklyChart.destroy();
            }

            weeklyChart = new Chart(canvas, {
                type: "bar",

                data: {
                    labels: labels,

                    datasets: [
                        {
                            label: "Completed",
                            data: completed,
                            backgroundColor: "#2e9d70"
                        },
                        {
                            label: "Missed",
                            data: missed,
                            backgroundColor: "#e45b5b"
                        },
                        {
                            label: "Scheduled",
                            data: scheduled,
                            backgroundColor: "#5685d8"
                        }
                    ]
                },

                options: {
                    responsive: true,
                    maintainAspectRatio: false,

                    scales: {
                        y: {
                            beginAtZero: true,
                            ticks: {
                                precision: 0
                            }
                        }
                    }
                }
            });

        } catch (error) {
            console.error("Weekly report error:", error);
        }
    }

    // =====================================================
    // EVENT LISTENERS
    // =====================================================

    $("activityForm")?.addEventListener("submit", saveActivity);

    $("cancelActivityEdit")?.addEventListener(
        "click",
        resetActivityForm
    );

    $("familyForm")?.addEventListener("submit", saveFamilyMember);

    $("cancelFamilyEdit")?.addEventListener(
        "click",
        resetFamilyForm
    );

    $("refreshButton")?.addEventListener("click", loadDashboard);

    // =====================================================
    // START DASHBOARD
    // =====================================================

    loadDashboard();

    // Refresh data every 30 seconds.
    setInterval(loadDashboard, 30000);
});
