//---------------------------------------------------------------------------

#pragma once

//---------------------------------------------------------------------------

static void PrintSingleParameter(const char *parameterName) {
  for (const ParameterData &data : PARAMETER_DATA) {
    if (Str::Eq(parameterName, data.name)) {
      Console::Printf(uintptr_t(data.value) <= 9 ? "%d\n" : "0x%p\n",
                      data.value);
      return;
    }
  }

  for (const DynamicParameterData &data : DYNAMIC_PARAMETER_DATA) {
    if (Str::Eq(parameterName, data.name)) {
      data.valueProvider();
      return;
    }
  }

  Console::Printf("ERR Unknown parameter %s\n", parameterName);
}

void GetParameter_Binding(void *context, const char *commandLine) {
  const char *parameterName = Str::FindFirst(commandLine, ' ');
  if (!parameterName) {
    Console::Printf("ERR No parameter specified\n\n");
    return;
  }

  do {
    ++parameterName;
    char *nextParameterName = (char*) Str::FindFirst(parameterName, ' ');
    if (nextParameterName != nullptr) {
      *nextParameterName = '\0';
    }
    PrintSingleParameter(parameterName);
    parameterName = nextParameterName;
  } while (parameterName != nullptr);

  Console::Printf("\n");
}

void ListParameters_Binding(void *context, const char *commandLine) {
  const ParameterData *staticParameter = std::begin(PARAMETER_DATA);
  const ParameterData *staticEnd = std::end(PARAMETER_DATA);

  const DynamicParameterData *dynamicParameter =
      std::begin(DYNAMIC_PARAMETER_DATA);
  const DynamicParameterData *dynamicParameterEnd =
      std::end(DYNAMIC_PARAMETER_DATA);

  Console::Printf("Available parameters:\n");
  while (staticParameter != staticEnd ||
         dynamicParameter != dynamicParameterEnd) {
    if (staticParameter == staticEnd) {
      Console::Printf("• %s\n", dynamicParameter->name);
      ++dynamicParameter;
    } else if (dynamicParameter == dynamicParameterEnd ||
               strcmp(staticParameter->name, dynamicParameter->name) < 0) {
      Console::Printf("• %s\n", staticParameter->name);
      ++staticParameter;
    } else {
      Console::Printf("• %s\n", dynamicParameter->name);
      ++dynamicParameter;
    }
  }

  Console::Printf("\n");
}

//---------------------------------------------------------------------------
