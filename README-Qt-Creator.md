# Open this project in Qt Creator

1. In Qt Creator, choose **File → Open File or Project**.
2. Open `CMakeLists.txt` in this directory. If you have a source archive, extract it first.
3. Choose a Qt kit with Qt Widgets, Network, and Multimedia installed, then configure and build.

On macOS, the kit also needs Qt Concurrent. Enable iCloud Drive in System Settings for the Apple Account that hosts invoices. Submitting the Invoice Form creates a local PDF and automatically publishes a read-only iCloud download link. Use **Publish invoice PDF** to renew an expired link from the saved PDF.

## Invoice payments

1. Deploy the website and its Firestore rules from the Website project.
2. In Firebase Authentication, find each technician’s user UID. In the Firestore console, add an `invoiceStaff/<uid>` document for each authorized technician.


Publish the invoice PDF, save the repair as **Ready For Pickup**, then select it in **Public record** and click **Enable Stripe payments**. The website shows **Pay Now | Stripe** for that invoice. Stripe confirmation marks the repair **Done!** and unlocks the PDF already published from the app. You can close the app while Stripe confirms the payment.

For local testing, configure the build with `-DIDYLLWILD_STRIPE_SANDBOX=ON`. Use the sandbox staff account and invoice fixtures from the website’s Stripe setup instructions. This build uses emulators on the same Mac (including iOS Simulator). Standard builds require the live payment service at the website.
