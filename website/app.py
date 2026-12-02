

from flask import (
    Flask, render_template, jsonify, request,
    redirect, url_for, session, flash
)
from pathlib import Path
from datetime import date, datetime, timedelta
from functools import wraps
import hashlib
import hmac
import secrets
import os
import re


# ============================================================
# CONFIGURATION
# ============================================================

app = Flask(__name__)

PROJECT_FOLDER = Path(__file__).resolve().parent.parent

PROFILES_FILE = PROJECT_FOLDER / "profiles_data.txt"
CREDENTIALS_FILE = PROJECT_FOLDER / "login_credentials.txt"
SECRET_FILE = PROJECT_FOLDER / ".flask_secret_key"
RESET_CODE_FILE = PROJECT_FOLDER / ".password_reset_code_hash"

PBKDF2_ITERATIONS = 310000

app.config["SECRET_KEY"] = None
app.config["PERMANENT_SESSION_LIFETIME"] = timedelta(hours=8)
app.config["SESSION_COOKIE_HTTPONLY"] = True
app.config["SESSION_COOKIE_SAMESITE"] = "Lax"
app.config["SESSION_COOKIE_SECURE"] = False


class StorageError(Exception):
    """Raised when an existing data file cannot safely be read."""


# ============================================================
# GENERAL HELPERS
# ============================================================

def clean_text(value):
    if value is None:
        return ""
    return str(value).strip()


def valid_text(value, maximum=200):
    value = clean_text(value)
    return (
        bool(value)
        and len(value) <= maximum
        and "\n" not in value
        and "\r" not in value
    )


def valid_profile_id(profile_id):
    return bool(re.fullmatch(r"P\d+", clean_text(profile_id)))


def atomic_write(path, content):
    """Write to a temporary file before replacing the original."""
    path = Path(path)
    temporary = path.with_name(path.name + ".tmp")

    try:
        with open(temporary, "w", encoding="utf-8", newline="\n") as file:
            file.write(content)
            file.flush()
            os.fsync(file.fileno())

        os.replace(temporary, path)

    except Exception:
        try:
            if temporary.exists():
                temporary.unlink()
        except OSError:
            pass
        raise


def restore_file(path, previous_content, previously_existed):
    path = Path(path)

    if previously_existed:
        atomic_write(path, previous_content)
    elif path.exists():
        path.unlink()


def load_secret_key():
    if SECRET_FILE.exists():
        try:
            value = SECRET_FILE.read_text(encoding="utf-8").strip()

            if len(value) >= 32:
                return value

        except OSError as error:
            raise StorageError(
                "The Flask secret-key file cannot be read. "
                "No data has been changed."
            ) from error

        raise StorageError(
            "The Flask secret-key file is invalid. "
            "No data has been changed."
        )

    value = secrets.token_hex(32)
    atomic_write(SECRET_FILE, value)
    return value


try:
    app.config["SECRET_KEY"] = load_secret_key()
except StorageError as error:
    raise RuntimeError(str(error)) from error


def today_string():
    return date.today().isoformat()


def parse_date(value):
    try:
        return datetime.strptime(
            clean_text(value),
            "%Y-%m-%d"
        ).date()
    except (ValueError, TypeError):
        return None


# ============================================================
# TIME HELPERS
# ============================================================

def valid_time(value):
    """Website activity times use 12-hour AM/PM format."""
    value = clean_text(value)

    return re.fullmatch(
        r"(0[1-9]|1[0-2]):([0-5]\d) (AM|PM)",
        value
    ) is not None


def display_time(value):
    """Display older 24-hour times in 12-hour AM/PM format."""
    value = clean_text(value)

    if valid_time(value):
        return value

    try:
        parsed = datetime.strptime(value, "%H:%M")
        return parsed.strftime("%I:%M %p")
    except ValueError:
        return value


# ============================================================
# PROFILE STORAGE
# ============================================================

def read_profiles():
    if not PROFILES_FILE.exists():
        return []

    try:
        lines = PROFILES_FILE.read_text(
            encoding="utf-8"
        ).splitlines()

    except OSError as error:
        raise StorageError(
            "Cannot read profiles_data.txt. No changes were made."
        ) from error

    try:
        if len(lines) < 2:
            raise ValueError("The profile file is incomplete.")

        if lines[0].strip() != "ELDERLY_ROUTINE_MONITOR_PROFILES_V1":
            raise ValueError("Unexpected profile file header.")

        count = int(lines[1].strip())

        if count < 0 or count > 10000:
            raise ValueError("Invalid profile count.")

        profiles = []
        index = 2

        for _ in range(count):
            if index + 3 >= len(lines):
                raise ValueError("Incomplete profile record.")

            profile_id = lines[index].strip()
            name = lines[index + 1].strip()
            age = int(lines[index + 2].strip())
            family_count = int(lines[index + 3].strip())
            index += 4

            if not valid_profile_id(profile_id):
                raise ValueError("Invalid profile ID.")

            if not valid_text(name):
                raise ValueError("Invalid profile name.")

            if age < 1 or age > 130:
                raise ValueError("Invalid profile age.")

            if family_count < 0 or family_count > 1000:
                raise ValueError("Invalid family-member count.")

            family_members = []

            for _ in range(family_count):
                if index + 1 >= len(lines):
                    raise ValueError("Incomplete family-member record.")

                family_members.append({
                    "name": lines[index].strip(),
                    "phone": lines[index + 1].strip()
                })
                index += 2

            if index >= len(lines):
                raise ValueError("Missing activity count.")

            activity_count = int(lines[index].strip())
            index += 1

            if activity_count < 0 or activity_count > 10000:
                raise ValueError("Invalid activity count.")

            activities = []

            for _ in range(activity_count):
                if index + 3 >= len(lines):
                    raise ValueError("Incomplete activity record.")

                activities.append({
                    "name": lines[index].strip(),
                    "time": lines[index + 1].strip(),
                    "completion_date": lines[index + 2].strip(),
                    "alert_date": lines[index + 3].strip()
                })
                index += 4

            if index >= len(lines):
                raise ValueError("Missing alert count.")

            alert_count = int(lines[index].strip())
            index += 1

            if alert_count < 0 or alert_count > 100000:
                raise ValueError("Invalid alert count.")

            alerts = []

            for _ in range(alert_count):
                if index >= len(lines):
                    raise ValueError("Incomplete alert history.")

                alerts.append(lines[index].strip())
                index += 1

            profiles.append({
                "id": profile_id,
                "name": name,
                "age": age,
                "family": family_members,
                "activities": activities,
                "alerts": alerts
            })

        if any(line.strip() for line in lines[index:]):
            raise ValueError("Unexpected extra data in profile file.")

        ids = [profile["id"] for profile in profiles]

        if len(ids) != len(set(ids)):
            raise ValueError("Duplicate profile IDs found.")

        return profiles

    except (ValueError, IndexError, TypeError) as error:
        raise StorageError(
            "profiles_data.txt appears incomplete or invalid. "
            "The website has stopped this operation to protect your profiles. "
            "Do not delete or replace the file."
        ) from error


def serialize_profiles(profiles):
    lines = [
        "ELDERLY_ROUTINE_MONITOR_PROFILES_V1",
        str(len(profiles))
    ]

    for profile in profiles:
        profile_id = clean_text(profile["id"])
        name = clean_text(profile["name"])
        age = int(profile["age"])

        if not valid_profile_id(profile_id):
            raise ValueError("Invalid profile ID.")

        if not valid_text(name):
            raise ValueError("Invalid profile name.")

        if age < 1 or age > 130:
            raise ValueError("Invalid age.")

        family = profile.get("family", [])
        activities = profile.get("activities", [])
        alerts = profile.get("alerts", [])

        lines.extend([
            profile_id,
            name,
            str(age),
            str(len(family))
        ])

        for member in family:
            member_name = clean_text(member["name"])
            phone = clean_text(member["phone"])

            if not valid_text(member_name):
                raise ValueError("Invalid family-member name.")

            if not valid_text(phone, 30):
                raise ValueError("Invalid phone number.")

            lines.extend([member_name, phone])

        lines.append(str(len(activities)))

        for activity in activities:
            activity_name = clean_text(activity["name"])
            activity_time = clean_text(activity["time"])
            completion_date = clean_text(
                activity.get("completion_date", "")
            )
            alert_date = clean_text(
                activity.get("alert_date", "")
            )

            if not valid_text(activity_name):
                raise ValueError("Invalid activity name.")

            if not valid_text(activity_time, 40):
                raise ValueError("Invalid activity time.")

            if completion_date and not valid_text(completion_date, 30):
                raise ValueError("Invalid completion date.")

            if alert_date and not valid_text(alert_date, 30):
                raise ValueError("Invalid alert date.")

            lines.extend([
                activity_name,
                activity_time,
                completion_date,
                alert_date
            ])

        lines.append(str(len(alerts)))

        for alert in alerts:
            alert = clean_text(alert)

            if "\n" in alert or "\r" in alert:
                raise ValueError("Invalid alert history entry.")

            lines.append(alert)

    return "\n".join(lines) + "\n"


def save_profiles(profiles):
    atomic_write(
        PROFILES_FILE,
        serialize_profiles(profiles)
    )


def find_profile(profiles, profile_id):
    for profile in profiles:
        if profile["id"] == profile_id:
            return profile
    return None


def generate_next_profile_id(profiles):
    highest = 0

    for profile in profiles:
        match = re.fullmatch(r"P(\d+)", profile["id"])

        if match:
            highest = max(highest, int(match.group(1)))

    return f"P{highest + 1}"


# ============================================================
# WEEKLY SCHEDULE AND HISTORY FILES
# ============================================================

def schedule_file(profile_id):
    if not valid_profile_id(profile_id):
        raise ValueError("Invalid profile ID.")

    return PROJECT_FOLDER / f"weekly_schedule_{profile_id}.txt"


def history_file(profile_id):
    if not valid_profile_id(profile_id):
        raise ValueError("Invalid profile ID.")

    return PROJECT_FOLDER / f"weekly_history_{profile_id}.txt"


def read_weekly_schedule(profile_id):
    path = schedule_file(profile_id)

    if not path.exists():
        return None

    try:
        return [
            line.strip()
            for line in path.read_text(
                encoding="utf-8"
            ).splitlines()
            if line.strip()
        ]

    except OSError as error:
        raise StorageError(
            f"Cannot read the weekly schedule for {profile_id}."
        ) from error


def save_profile_and_schedule(profiles, profile):
    """Update profile storage and permanent weekly schedule."""
    profile_path = PROFILES_FILE
    schedule_path = schedule_file(profile["id"])

    old_profile_exists = profile_path.exists()
    old_schedule_exists = schedule_path.exists()

    try:
        old_profile = (
            profile_path.read_text(encoding="utf-8")
            if old_profile_exists else None
        )

        old_schedule = (
            schedule_path.read_text(encoding="utf-8")
            if old_schedule_exists else None
        )

    except OSError as error:
        raise StorageError(
            "Could not safely read existing data before saving."
        ) from error

    try:
        schedule_content = "\n".join(
            activity["name"] for activity in profile["activities"]
        )

        if schedule_content:
            schedule_content += "\n"

        atomic_write(schedule_path, schedule_content)
        save_profiles(profiles)

    except Exception:
        try:
            restore_file(
                schedule_path,
                old_schedule,
                old_schedule_exists
            )
            restore_file(
                profile_path,
                old_profile,
                old_profile_exists
            )
        except Exception:
            app.logger.exception("Could not restore files after save failure")

        raise


# ============================================================
# PASSWORD AND CREDENTIAL STORAGE
# ============================================================

def read_credentials():
    if not CREDENTIALS_FILE.exists():
        return {}

    try:
        lines = CREDENTIALS_FILE.read_text(
            encoding="utf-8"
        ).splitlines()

    except OSError as error:
        raise StorageError(
            "Cannot read login_credentials.txt. No changes were made."
        ) from error

    try:
        if len(lines) < 2:
            raise ValueError("Credential file is incomplete.")

        if lines[0].strip() != "ELDERLY_ROUTINE_MONITOR_CREDENTIALS_V1":
            raise ValueError("Unexpected credential file header.")

        count = int(lines[1].strip())

        if count < 0 or count > 10000:
            raise ValueError("Invalid credential count.")

        credentials = {}
        index = 2

        for _ in range(count):
            if index + 3 >= len(lines):
                raise ValueError("Incomplete credential record.")

            profile_id = lines[index].strip()
            username = lines[index + 1].strip()
            salt = lines[index + 2].strip()
            password_hash = lines[index + 3].strip()
            index += 4

            if not valid_profile_id(profile_id):
                raise ValueError("Invalid credential profile ID.")

            if not valid_text(username):
                raise ValueError("Invalid username.")

            if profile_id in credentials:
                raise ValueError("Duplicate credential profile ID.")

            if not re.fullmatch(r"[0-9a-fA-F]{32}", salt):
                raise ValueError("Invalid password salt.")

            if not re.fullmatch(r"[0-9a-fA-F]{64}", password_hash):
                raise ValueError("Invalid password hash.")

            credentials[profile_id] = {
                "username": username,
                "salt": salt,
                "hash": password_hash
            }

        if any(line.strip() for line in lines[index:]):
            raise ValueError("Unexpected extra credential data.")

        return credentials

    except (ValueError, IndexError, TypeError) as error:
        raise StorageError(
            "login_credentials.txt appears incomplete or invalid. "
            "The website has stopped this operation to protect passwords. "
            "Do not delete or replace the file."
        ) from error


def save_credentials(credentials):
    lines = [
        "ELDERLY_ROUTINE_MONITOR_CREDENTIALS_V1",
        str(len(credentials))
    ]

    for profile_id, record in credentials.items():
        lines.extend([
            profile_id,
            record["username"],
            record["salt"],
            record["hash"]
        ])

    atomic_write(CREDENTIALS_FILE, "\n".join(lines) + "\n")


def create_password_hash(password):
    salt = secrets.token_bytes(16)

    password_hash = hashlib.pbkdf2_hmac(
        "sha256",
        password.encode("utf-8"),
        salt,
        PBKDF2_ITERATIONS,
        dklen=32
    )

    return salt.hex(), password_hash.hex()


def verify_password(password, salt_hex, expected_hash):
    try:
        salt = bytes.fromhex(salt_hex)
        expected = bytes.fromhex(expected_hash)

        actual = hashlib.pbkdf2_hmac(
            "sha256",
            password.encode("utf-8"),
            salt,
            PBKDF2_ITERATIONS,
            dklen=32
        )

        return hmac.compare_digest(actual, expected)

    except (ValueError, TypeError):
        return False


def valid_password(password):
    return (
        isinstance(password, str)
        and len(password) >= 8
        and len(password) <= 128
    )


# ============================================================
# PASSWORD RECOVERY CODE
# ============================================================

def load_or_create_reset_code():
    if RESET_CODE_FILE.exists():
        return

    recovery_code = secrets.token_hex(4).upper()

    code_hash = hashlib.sha256(
        recovery_code.encode("utf-8")
    ).hexdigest()

    atomic_write(RESET_CODE_FILE, code_hash + "\n")

    print("\n========================================")
    print("WEBSITE PASSWORD RECOVERY CODE")
    print("========================================")
    print(recovery_code)
    print("Keep this code safe.")
    print("========================================\n")


def verify_reset_code(code):
    if not RESET_CODE_FILE.exists():
        return False

    try:
        expected = RESET_CODE_FILE.read_text(
            encoding="utf-8"
        ).strip()
    except OSError:
        return False

    actual = hashlib.sha256(
        clean_text(code).upper().encode("utf-8")
    ).hexdigest()

    return hmac.compare_digest(actual, expected)


load_or_create_reset_code()


# ============================================================
# SESSION AND AUTHENTICATION
# ============================================================

def get_current_profile():
    profile_id = session.get("profile_id")

    if not profile_id:
        return None

    profiles = read_profiles()
    return find_profile(profiles, profile_id)


def login_required(function):
    @wraps(function)
    def wrapper(*args, **kwargs):
        if not session.get("profile_id"):
            if request.path.startswith("/api/"):
                return jsonify({
                    "success": False,
                    "message": "Please log in again."
                }), 401

            return redirect(url_for("login"))

        try:
            profile = get_current_profile()

        except StorageError as error:
            if request.path.startswith("/api/"):
                return jsonify({
                    "success": False,
                    "message": str(error)
                }), 500

            return str(error), 500

        if profile is None:
            session.clear()

            if request.path.startswith("/api/"):
                return jsonify({
                    "success": False,
                    "message": "Profile not found. Please log in again."
                }), 401

            return redirect(url_for("login"))

        return function(*args, **kwargs)

    return wrapper


def api_error(message, status=400):
    return jsonify({
        "success": False,
        "message": message
    }), status


def valid_phone(phone):
    digits = re.sub(r"\D", "", clean_text(phone))
    return 10 <= len(digits) <= 15


def get_json_data():
    data = request.get_json(silent=True)
    return data if isinstance(data, dict) else {}


# ============================================================
# LOGIN, REGISTRATION AND LOGOUT
# ============================================================

@app.route("/login", methods=["GET", "POST"])
def login():
    if session.get("profile_id"):
        return redirect(url_for("dashboard"))

    if request.method == "POST":
        username = clean_text(request.form.get("username"))
        password = request.form.get("password", "")

        try:
            profiles = read_profiles()
            credentials = read_credentials()

        except StorageError as error:
            flash(str(error), "error")
            return render_template("login.html")

        matched = None

        for profile_id, record in credentials.items():
            if record["username"].casefold() == username.casefold():
                matched = (profile_id, record)
                break

        if matched:
            profile_id, record = matched
            profile = find_profile(profiles, profile_id)

            if (
                profile
                and profile["name"].casefold() == username.casefold()
                and verify_password(
                    password,
                    record["salt"],
                    record["hash"]
                )
            ):
                session.clear()
                session["profile_id"] = profile_id
                session["username"] = record["username"]
                session.permanent = True

                return redirect(url_for("dashboard"))

        flash("Incorrect username or password.", "error")

    return render_template("login.html")


@app.route("/register", methods=["GET"])
def register():
    if session.get("profile_id"):
        return redirect(url_for("dashboard"))

    return render_template("register.html")


@app.route("/api/register", methods=["POST"])
def api_register():
    data = get_json_data()

    name = clean_text(data.get("name"))
    age_value = clean_text(data.get("age"))
    password = data.get("password", "")

    if not valid_text(name, 100):
        return api_error("Enter a valid name.")

    try:
        age = int(age_value)
    except (ValueError, TypeError):
        return api_error("Enter a valid age.")

    if age < 1 or age > 130:
        return api_error("Age must be between 1 and 130.")

    if not valid_password(password):
        return api_error("Password must contain at least 8 characters.")

    try:
        profiles = read_profiles()
        credentials = read_credentials()

        if any(
            profile["name"].casefold() == name.casefold()
            for profile in profiles
        ):
            return api_error("This name is already registered.")

        if any(
            record["username"].casefold() == name.casefold()
            for record in credentials.values()
        ):
            return api_error("This username is already registered.")

        profile_id = generate_next_profile_id(profiles)

        new_profile = {
            "id": profile_id,
            "name": name,
            "age": age,
            "family": [],
            "activities": [],
            "alerts": []
        }

        salt, password_hash = create_password_hash(password)

        new_credentials = dict(credentials)
        new_credentials[profile_id] = {
            "username": name,
            "salt": salt,
            "hash": password_hash
        }

        old_profile_exists = PROFILES_FILE.exists()
        old_profile_content = (
            PROFILES_FILE.read_text(encoding="utf-8")
            if old_profile_exists else None
        )

        profiles.append(new_profile)

        try:
            save_profiles(profiles)
            save_credentials(new_credentials)

        except Exception:
            restore_file(
                PROFILES_FILE,
                old_profile_content,
                old_profile_exists
            )
            raise

        session.clear()
        session["profile_id"] = profile_id
        session["username"] = name
        session.permanent = True

        return jsonify({
            "success": True,
            "message": "Registration successful.",
            "profile_id": profile_id,
            "username": name,
            "redirect": url_for("dashboard")
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Registration failed")
        return api_error(
            "Registration could not be completed. Existing data was protected.",
            500
        )


@app.route("/logout", methods=["POST"])
@login_required
def logout():
    session.clear()
    return redirect(url_for("login"))


# ============================================================
# FORGOT PASSWORD
# ============================================================

@app.route("/forgot-password", methods=["GET", "POST"])
def forgot_password():
    if request.method == "POST":
        username = clean_text(request.form.get("username"))
        recovery_code = clean_text(request.form.get("recovery_code"))
        new_password = request.form.get("new_password", "")
        confirm_password = request.form.get("confirm_password", "")

        if not valid_password(new_password):
            flash(
                "Password must contain at least 8 characters.",
                "error"
            )
            return render_template("forgot_password.html")

        if new_password != confirm_password:
            flash("Passwords do not match.", "error")
            return render_template("forgot_password.html")

        if not verify_reset_code(recovery_code):
            flash("Invalid recovery code.", "error")
            return render_template("forgot_password.html")

        try:
            profiles = read_profiles()
            credentials = read_credentials()

            matched_id = None

            for profile_id, record in credentials.items():
                if record["username"].casefold() == username.casefold():
                    matched_id = profile_id
                    break

            if not matched_id:
                flash("Username not found.", "error")
                return render_template("forgot_password.html")

            profile = find_profile(profiles, matched_id)

            if not profile:
                flash(
                    "The matching profile could not be found.",
                    "error"
                )
                return render_template("forgot_password.html")

            salt, password_hash = create_password_hash(new_password)

            updated = dict(credentials)
            updated[matched_id] = {
                "username": credentials[matched_id]["username"],
                "salt": salt,
                "hash": password_hash
            }

            save_credentials(updated)

            flash(
                "Password reset successfully. You can now log in.",
                "success"
            )
            return redirect(url_for("login"))

        except StorageError as error:
            flash(str(error), "error")

        except Exception:
            app.logger.exception("Password reset failed")
            flash(
                "Password could not be reset. Please try again.",
                "error"
            )

    return render_template("forgot_password.html")


# ============================================================
# DASHBOARD
# ============================================================

@app.route("/")
@login_required
def dashboard():
    return render_template("index.html")


@app.route("/api/profiles", methods=["GET"])
@login_required
def api_profiles():
    try:
        profile = get_current_profile()

        return jsonify({
            "success": True,
            "profiles": [{
                "id": profile["id"],
                "name": profile["name"],
                "age": profile["age"]
            }]
        })

    except StorageError as error:
        return api_error(str(error), 500)


def activity_status(activity):
    today = today_string()

    if activity.get("completion_date") == today:
        return "Completed"

    if activity.get("alert_date") == today:
        return "Missed"

    return "Pending"


@app.route("/api/data", methods=["GET"])
@login_required
def api_data():
    try:
        profile = get_current_profile()

        activities = []

        for activity in profile["activities"]:
            item = dict(activity)
            item["time_display"] = display_time(
                item.get("time", "")
            )
            item["status"] = activity_status(item)
            activities.append(item)

        return jsonify({
            "success": True,
            "profile": {
                "id": profile["id"],
                "name": profile["name"],
                "age": profile["age"]
            },
            "activities": activities,
            "family": profile["family"],
            "alerts": list(reversed(profile.get("alerts", []))),
            "totalActivities": len(activities),
            "totalFamily": len(profile["family"]),
            "totalAlerts": len(profile.get("alerts", []))
        })

    except StorageError as error:
        return api_error(str(error), 500)


# ============================================================
# ACTIVITY MANAGEMENT
# ============================================================

@app.route("/api/activities", methods=["POST"])
@login_required
def add_activity():
    data = get_json_data()

    name = clean_text(data.get("name"))
    activity_time = clean_text(data.get("time"))

    if not valid_text(name, 100):
        return api_error("Enter a valid activity name.")

    if not valid_time(activity_time):
        return api_error(
            "Enter the time in AM/PM format, for example 08:30 AM."
        )

    try:
        profiles = read_profiles()
        profile = find_profile(profiles, session["profile_id"])

        if not profile:
            return api_error("Profile not found.", 404)

        profile["activities"].append({
            "name": name,
            "time": activity_time,
            "completion_date": "",
            "alert_date": ""
        })

        save_profile_and_schedule(profiles, profile)

        return jsonify({
            "success": True,
            "message": "Activity added successfully."
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Add activity failed")
        return api_error("Could not add the activity.", 500)


@app.route("/api/activities/<int:activity_index>", methods=["PUT"])
@login_required
def edit_activity(activity_index):
    data = get_json_data()

    name = clean_text(data.get("name"))
    activity_time = clean_text(data.get("time"))

    if not valid_text(name, 100):
        return api_error("Enter a valid activity name.")

    if not valid_time(activity_time):
        return api_error(
            "Enter the time in AM/PM format, for example 08:30 AM."
        )

    try:
        profiles = read_profiles()
        profile = find_profile(profiles, session["profile_id"])

        if not profile:
            return api_error("Profile not found.", 404)

        if activity_index >= len(profile["activities"]):
            return api_error("Activity not found.", 404)

        profile["activities"][activity_index]["name"] = name
        profile["activities"][activity_index]["time"] = activity_time

        save_profile_and_schedule(profiles, profile)

        return jsonify({
            "success": True,
            "message": "Activity updated successfully."
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Edit activity failed")
        return api_error("Could not update the activity.", 500)


@app.route("/api/activities/<int:activity_index>", methods=["DELETE"])
@login_required
def delete_activity(activity_index):
    try:
        profiles = read_profiles()
        profile = find_profile(profiles, session["profile_id"])

        if not profile:
            return api_error("Profile not found.", 404)

        if activity_index >= len(profile["activities"]):
            return api_error("Activity not found.", 404)

        profile["activities"].pop(activity_index)
        save_profile_and_schedule(profiles, profile)

        return jsonify({
            "success": True,
            "message": "Activity deleted successfully."
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Delete activity failed")
        return api_error("Could not delete the activity.", 500)


# ============================================================
# WEEKLY HISTORY STORAGE
# ============================================================

def append_weekly_record(profile_id, record_type, activity_name):
    """
    C = Completed
    M = Missed
    None = Pending (remove today's previous status)
    """
    path = history_file(profile_id)
    record_date = today_string()

    try:
        existing_lines = (
            path.read_text(encoding="utf-8").splitlines()
            if path.exists() else []
        )
    except OSError as error:
        raise StorageError(
            "Cannot read the weekly history file."
        ) from error

    matching_lines = []

    for line in existing_lines:
        parts = line.split("|", 2)

        if len(parts) != 3:
            matching_lines.append(line)
            continue

        old_type, old_date, old_name = parts

        if old_date == record_date and old_name == activity_name:
            continue

        matching_lines.append(line)

    if record_type in ("C", "M"):
        matching_lines.append(
            f"{record_type}|{record_date}|{activity_name}"
        )

    try:
        content = (
            "\n".join(matching_lines) + "\n"
            if matching_lines else ""
        )
        atomic_write(path, content)

    except OSError as error:
        raise StorageError(
            "Cannot update the weekly history file."
        ) from error


# ============================================================
# COMPLETE / MISS ACTIVITY
# ============================================================

@app.route(
    "/api/activities/<int:activity_index>/status",
    methods=["POST"]
)
@login_required
def update_activity_status(activity_index):
    data = get_json_data()
    requested_status = clean_text(data.get("status")).lower()

    if requested_status not in ("completed", "missed", "pending"):
        return api_error("Invalid activity status.")

    try:
        profiles = read_profiles()
        profile = find_profile(profiles, session["profile_id"])

        if not profile:
            return api_error("Profile not found.", 404)

        if activity_index >= len(profile["activities"]):
            return api_error("Activity not found.", 404)

        profile.setdefault("alerts", [])

        activity = profile["activities"][activity_index]
        today = today_string()
        activity_name = activity["name"]

        # Preserve existing files in case an operation fails.
        old_profile_exists = PROFILES_FILE.exists()
        old_profile_content = (
            PROFILES_FILE.read_text(encoding="utf-8")
            if old_profile_exists else None
        )

        old_history_path = history_file(profile["id"])
        old_history_exists = old_history_path.exists()
        old_history_content = (
            old_history_path.read_text(encoding="utf-8")
            if old_history_exists else None
        )

        old_completion_date = activity.get("completion_date", "")
        old_alert_date = activity.get("alert_date", "")
        old_alerts = list(profile["alerts"])

        if requested_status == "completed":
            activity["completion_date"] = today
            activity["alert_date"] = ""
            record_type = "C"

        elif requested_status == "missed":
            activity["completion_date"] = ""
            activity["alert_date"] = today
            record_type = "M"

            alert_message = (
                f"{activity_name} was missed on "
                f"{date.today().strftime('%d %b %Y')}."
            )

            # Do not add the same alert more than once.
            if alert_message not in profile["alerts"]:
                profile["alerts"].append(alert_message)

        else:
            activity["completion_date"] = ""
            activity["alert_date"] = ""
            record_type = None

        try:
            # Save the profile and its alert history.
            save_profiles(profiles)

            app.logger.info(
                "Saved profile %s after status update. Alert count: %s",
                profile["id"],
                len(profile["alerts"])
            )

            # Read the file again to confirm the alert was saved.
            saved_profiles = read_profiles()
            saved_profile = find_profile(
                saved_profiles,
                profile["id"]
            )

            if saved_profile is None:
                raise StorageError(
                    "Profile could not be found after saving."
                )

            if requested_status == "missed":
                if alert_message not in saved_profile.get("alerts", []):
                    raise StorageError(
                        "The missed alert could not be verified in "
                        "profiles_data.txt."
                    )

            # Save the weekly Completed/Missed record.
            append_weekly_record(
                profile["id"],
                record_type,
                activity_name
            )

        except Exception:
            # Restore the previous in-memory values.
            activity["completion_date"] = old_completion_date
            activity["alert_date"] = old_alert_date
            profile["alerts"] = old_alerts

            # Restore both files to their previous contents.
            try:
                restore_file(
                    PROFILES_FILE,
                    old_profile_content,
                    old_profile_exists
                )

                restore_file(
                    old_history_path,
                    old_history_content,
                    old_history_exists
                )
            except Exception:
                app.logger.exception(
                    "Could not restore data after status update failure"
                )

            raise

        app.logger.info(
            "Activity '%s' for profile %s marked as %s.",
            activity_name,
            profile["id"],
            requested_status
        )

        return jsonify({
            "success": True,
            "message": f"Activity marked as {requested_status.title()}.",
            "alerts": len(saved_profile.get("alerts", []))
        })

    except StorageError as error:
        app.logger.error("Status update storage error: %s", error)
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Activity status update failed")
        return api_error(
            "Could not update the activity status. Check the Flask terminal.",
            500
        )


# ============================================================
# FAMILY MEMBER MANAGEMENT
# ============================================================

@app.route("/api/family", methods=["POST"])
@login_required
def add_family_member():
    data = get_json_data()

    name = clean_text(data.get("name"))
    phone = clean_text(data.get("phone"))

    if not valid_text(name, 100):
        return api_error("Enter a valid family-member name.")

    if not valid_phone(phone):
        return api_error(
            "Enter a valid phone number containing 10 to 15 digits."
        )

    try:
        profiles = read_profiles()
        profile = find_profile(profiles, session["profile_id"])

        if not profile:
            return api_error("Profile not found.", 404)

        profile["family"].append({
            "name": name,
            "phone": phone
        })

        save_profiles(profiles)

        return jsonify({
            "success": True,
            "message": "Family member added successfully."
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Add family member failed")
        return api_error(
            "Could not add the family member.",
            500
        )


@app.route("/api/family/<int:member_index>", methods=["PUT"])
@login_required
def edit_family_member(member_index):
    data = get_json_data()

    name = clean_text(data.get("name"))
    phone = clean_text(data.get("phone"))

    if not valid_text(name, 100):
        return api_error("Enter a valid family-member name.")

    if not valid_phone(phone):
        return api_error(
            "Enter a valid phone number containing 10 to 15 digits."
        )

    try:
        profiles = read_profiles()
        profile = find_profile(profiles, session["profile_id"])

        if not profile:
            return api_error("Profile not found.", 404)

        if member_index >= len(profile["family"]):
            return api_error("Family member not found.", 404)

        profile["family"][member_index] = {
            "name": name,
            "phone": phone
        }

        save_profiles(profiles)

        return jsonify({
            "success": True,
            "message": "Family member updated successfully."
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Edit family member failed")
        return api_error(
            "Could not update the family member.",
            500
        )


@app.route("/api/family/<int:member_index>", methods=["DELETE"])
@login_required
def delete_family_member(member_index):
    try:
        profiles = read_profiles()
        profile = find_profile(profiles, session["profile_id"])

        if not profile:
            return api_error("Profile not found.", 404)

        if member_index >= len(profile["family"]):
            return api_error("Family member not found.", 404)

        profile["family"].pop(member_index)
        save_profiles(profiles)

        return jsonify({
            "success": True,
            "message": "Family member deleted successfully."
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Delete family member failed")
        return api_error(
            "Could not delete the family member.",
            500
        )


# ============================================================
# WEEKLY REPORT
# ============================================================

def read_weekly_data(profile_id, profile):
    path = history_file(profile_id)

    try:
        history_lines = (
            path.read_text(encoding="utf-8").splitlines()
            if path.exists() else []
        )
    except OSError as error:
        raise StorageError(
            "Cannot read the weekly history file."
        ) from error

    schedule = read_weekly_schedule(profile_id)

    if schedule is None:
        schedule = [
            activity["name"]
            for activity in profile["activities"]
        ]

    today = date.today()
    result = []
    latest_status = {}

    for line in history_lines:
        parts = line.split("|", 2)

        if len(parts) != 3:
            continue

        record_type, record_date, activity_name = parts

        if record_type not in ("C", "M"):
            continue

        if parse_date(record_date) is None:
            continue

        latest_status[(record_date, activity_name)] = record_type

    # Today and the next six days.
    for day_offset in range(7):
        current_day = today + timedelta(days=day_offset)
        date_value = current_day.isoformat()

        scheduled_count = len(schedule)
        completed_count = 0
        missed_count = 0

        for activity_name in schedule:
            status = latest_status.get(
                (date_value, activity_name)
            )

            if status == "C":
                completed_count += 1
            elif status == "M":
                missed_count += 1

        pending_count = max(
            0,
            scheduled_count - completed_count - missed_count
        )

        result.append({
            "date": date_value,
            "day": current_day.strftime("%a"),
            "scheduled": scheduled_count,
            "completed": completed_count,
            "missed": missed_count,
            "pending": pending_count
        })

    totals = {
        "scheduled": sum(item["scheduled"] for item in result),
        "completed": sum(item["completed"] for item in result),
        "missed": sum(item["missed"] for item in result)
    }

    totals["pending"] = max(
        0,
        totals["scheduled"]
        - totals["completed"]
        - totals["missed"]
    )

    totals["percentage"] = (
        round(
            totals["completed"] / totals["scheduled"] * 100
        )
        if totals["scheduled"] else 0
    )

    return {
        "days": result,
        "totals": totals
    }


@app.route("/api/weekly", methods=["GET"])
@login_required
def api_weekly():
    try:
        profile = get_current_profile()

        report = read_weekly_data(
            profile["id"],
            profile
        )

        return jsonify({
            "success": True,
            "weekly": report
        })

    except StorageError as error:
        return api_error(str(error), 500)

    except Exception:
        app.logger.exception("Weekly report failed")
        return api_error(
            "Could not load the weekly report.",
            500
        )


# ============================================================
# ERROR HANDLERS
# ============================================================

@app.errorhandler(404)
def page_not_found(error):
    if request.path.startswith("/api/"):
        return api_error(
            "The requested item was not found.",
            404
        )

    return "Page not found.", 404


@app.errorhandler(500)
def internal_server_error(error):
    if request.path.startswith("/api/"):
        return api_error(
            "An internal error occurred.",
            500
        )

    return (
        "An internal error occurred. Please try again.",
        500
    )


# ============================================================
# START WEBSITE
# ============================================================

if __name__ == "__main__":
    print("\n========================================")
    print("       ELDERLY ROUTINE MONITOR")
    print("========================================")
    print("Project folder:", PROJECT_FOLDER)
    print("Profiles file:", PROFILES_FILE)
    print("Website starting...")
    print("Open: http://localhost:5000")
    print("Press CTRL+C to stop the website.")
    print("========================================\n")

    app.run(
        host="127.0.0.1",
        port=5000,
        debug=False,
        threaded=True
    )
