# 🧭 OS Project Workflow

Welcome to your personal repository for an OS project! This repository is a
**fork** of the official base repository for the project and is your private
workspace for development and submission. Work committed to the `main` branch
will be pulled for grading. Tests on your solution will be run in the GitLab
runner therefore it is recommended that you check pipelines' outputs.

Whether you're working individually or in a team, this guide explains how to
stay in sync and structure your workflow correctly.

---

## 🔄 Keeping Your Fork Up to Date

This repository is a fork, so it's your responsibility to **pull updates** (
e.g., new test cases or spec changes) from the base repository.

### 🛠️ Sync Using Git GUI:

You can click the "Update Fork" button whenever there is an update in the base
repository.

### 🔧 Handling Merge Conflicts (Git CLI):

Sometimes, there might be merge conflicts that Git GUI cannot handle. Use Git
CLI to manually sync:

```bash
# Fetch the latest changes
git fetch upstream

# Merge into your fork
git merge upstream/main

# Resolve conflicts, then stage the changes:
git add <conflicted-files>

# Commit the resolved merge
git commit

# Push updates to your fork
git push
```

> 🚨 **Tip**: Always run `git pull` / `git fetch` before starting new
> development.

---

## 💡 Development Tips (Optional)

> These are just suggestions—feel free to follow your preferred workflow.

### Individual Repositories

If you're working alone, you can push commits directly to the `main` branch:

```bash
# Stage and commit your changes
git add .
git commit -m "Implemented part A"

# Push to main
git push origin main
```

### Team Repositories

When collaborating, it's often helpful to isolate features on branches:

```bash
# Create a personal feature branch
git checkout -b <your-netid>-feature

# Work on your changes, then stage and commit
git add .
git commit -m "Work on feature X"

# Push your branch and open a merge request
git push -u origin <your-netid>-feature
```

> You can then open a merge request into `main` for team review.

---

## 🔔 Reminders

- Keep your fork synced regularly.
- Monitor announcements for important updates.
- Make sure you commit and push your code before the due date. The `main`
  branch will be used by the grading script.

