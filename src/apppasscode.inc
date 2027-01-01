// Included by liveaccount.cpp. This passcode gates the foreground application.
namespace {
bool validPasscode(const QString& passcode)
{
    if(passcode.size()<8||passcode.size()>32)return false;
    for(const QChar character:passcode)
        if(character<QLatin1Char('0')||character>QLatin1Char('9'))return false;
    return true;
}
}

bool LiveAccount::appPasscodeEnabled() const
{
    return !prefs_.appPasscodeVerifier().isEmpty();
}

bool LiveAccount::verifyAppPasscode(const QString& passcode)
{
    if(appPasscodeClock_.isValid()&&appPasscodeClock_.elapsed()<2000) {
        appPasscodeMessage_=tr("Wait a moment before trying again.");
        return false;
    }
    appPasscodeClock_.start();
    const auto verifier=prefs_.appPasscodeVerifier();
    bool matches=false;
    if(validPasscode(passcode)&&verifier.size()<int(crypto_pwhash_STRBYTES)&&
       verifier.startsWith("$argon2id$")&&!verifier.contains('\0')&&sodium_init()>=0) {
        auto raw=passcode.toLatin1();
        matches=crypto_pwhash_str_verify(verifier.constData(),raw.constData(),qulonglong(raw.size()))==0;
        wipe(raw);
    }
    appPasscodeMessage_=matches?QString():tr("Incorrect app passcode.");
    return matches;
}

bool LiveAccount::changeAppPasscode(const QString& previous,const QString& replacement)
{
    if(!foreground()||screenOff_||touchLocked_||busy()||!protectSavedMemory())return false;
    if(appPasscodeEnabled()&&!verifyAppPasscode(previous)){emit changed();return false;}
    QByteArray verifier;
    if(!replacement.isEmpty()) {
        if(!validPasscode(replacement)) {
            appPasscodeMessage_=tr("Use 8 to 32 digits for the app passcode.");
            emit changed();
            return false;
        }
        auto raw=replacement.toLatin1();
        char hash[crypto_pwhash_STRBYTES]{};
        const bool generated=sodium_init()>=0&&crypto_pwhash_str(hash,raw.constData(),qulonglong(raw.size()),
            crypto_pwhash_OPSLIMIT_INTERACTIVE,crypto_pwhash_MEMLIMIT_INTERACTIVE)==0;
        wipe(raw);
        if(generated)verifier=QByteArray(hash);
        sodium_memzero(hash,sizeof hash);
        if(!generated){appPasscodeMessage_=tr("Could not protect this passcode.");emit changed();return false;}
    }
    const bool saved=prefs_.saveAppPasscodeVerifier(verifier);
    appPasscodeMessage_=saved?QString():tr("Could not save the app passcode setting.");
    appPasscodeClock_.invalidate();
    emit changed();
    return saved;
}

bool LiveAccount::unlockApp(const QString& passcode)
{
    if(!appLocked_||screenOff_||touchLocked_||getuid()==0||getuid()!=geteuid()||getgid()!=getegid()||
       QGuiApplication::applicationState()!=Qt::ApplicationActive||!protectSavedMemory())return false;
    if(!verifyAppPasscode(passcode)){emit changed();return false;}
    appLocked_=false;
    appPasscodeClock_.invalidate();
    resumeForeground();
    return true;
}

void LiveAccount::lockApp()
{
    if(appLocked_||!appPasscodeEnabled())return;
    appLocked_=true;
    appPasscodeMessage_.clear();
    expireBackground(tr("Newuser Storage M is locked."));
}
